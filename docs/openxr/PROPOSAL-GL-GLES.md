# OpenXR — Proposal: shared GL/GLES output (Phase 7)

Status: proposal for approval. No code written. Companion to `DESIGN.md`
(D10, D11) and the Phase 7 recon in `FINDINGS.md`.

## 1. Problem

The XR backend is D3D11 only. `CWinSystemOpenXR` derives from
`CWinSystemWin32DX`, and `CXrD3D11Output` mixes API-neutral work (instance,
session, input, layer table, quad placement, frame submission) with D3D11
work (`ID3D11Texture2D` image lists, `AcquireImage` returning a texture and
view format). The Flatpak (Frame) and Quest targets both need GL or GLES.

## 2. What the headers confirm (1.1.65, `openxr_platform.h`)

| Target | Extension | Session binding | Image struct |
|---|---|---|---|
| Quest / Android | `XR_KHR_opengl_es_enable` | `XrGraphicsBindingOpenGLESAndroidKHR` (EGLDisplay, EGLConfig, EGLContext) | `XrSwapchainImageOpenGLESKHR` (`uint32_t image`) |
| Linux, X11 | `XR_KHR_opengl_enable` | `XrGraphicsBindingOpenGLXlibKHR` (Display, visualid, GLXFBConfig, GLXDrawable, GLXContext) | `XrSwapchainImageOpenGLKHR` |
| Linux, Wayland | `XR_KHR_opengl_enable` | `XrGraphicsBindingOpenGLWaylandKHR` (display only) | same |
| Linux, EGL (Monado only) | `XR_MNDX_egl_enable` | `XrGraphicsBindingEGLMNDX` (getProcAddress, EGLDisplay, EGLConfig, EGLContext) | GL or GLES image per the enable extension used |

Both image structs are a bare GL texture name. Which Linux binding is used
depends on the Frame spike (section 6); Quest needs no spike for this part.

Not verified: the Wayland binding carries no context, so how the runtime
shares textures with the application's context there is unknown. Treat
Wayland as the last option.

## 3. Proposed design

### 3.1 Split the output (PR A, no behaviour change)

Extract the API-neutral half of `CXrD3D11Output` into `CXrOutput`
(instance, session, input, placement, layer table, `SubmitFrame`,
`KeepAlive`, `ProcessEvents`, recovery). It handles images as indexes into
a per-swapchain list and asks the binding for the API-specific parts.
`CXrD3D11Output` shrinks to what only D3D11 needs.

`IXrGraphicsBinding` gains:

- `EnumerateImages(IXrApi&, XrSwapchain)`: fills the binding's own image
  list and returns the count. The base never sees `ID3D11Texture2D` or a GL
  name.
- `SwapchainCreateFlags/Usage`: color-attachment usage is already requested;
  keep it in the binding because GL has no sampled/cast distinction.

Rejected: a second `CXrGLOutput` copied from the D3D11 one. It doubles the
frame-loop, recovery and layer code that is hardest to test, and every fix
would land twice.

Reviewability: PR A moves code and adds no feature. It is verified by the
existing 30+ gtest cases, a Windows ON build and the same SteamVR run as
today.

### 3.2 GL render target (PR B)

The D3D11 backend redirects `DX::DeviceResources` backbuffer/RTV (D10). GL
has no backbuffer object to redirect, so:

- Per swapchain image, create an FBO with the image as the color attachment,
  and one shared depth/stencil renderbuffer per swapchain size (same reason
  as 1c: depth must match the target).
- Add `CRenderSystemGL/GLES` hooks, no-ops by default: a method that makes
  the external FBO "the default framebuffer" for Kodi code, so a
  `glBindFramebuffer(.., 0)` meaning "screen" lands on it.

Open point (spike before PR B): Kodi code that restores the default
framebuffer uses 0 directly. Initial grep: `CFrameBufferObject`
(`VideoRenderers/FrameBufferObject.cpp`, 6 binds), `DRMPRIMECaptureGLES.cpp`
(2), `CaptureBlit.cpp` and `CGuiCompositeGLES`. The spike lists every restore
site and decides between (a) a `GetDefaultFramebuffer()` accessor those sites
call, or (b) re-binding the target after each known site. Preference is (a)
if the site count stays small; a wide change here is a scope change to be
reported before continuing.

`CGuiCompositeGLES` (`rendering/gles/`, the HDR GUI FBO) is the existing
precedent for drawing the GUI into a texture-backed FBO and is not reused
as is: it composites against video in one backbuffer, whereas XR keeps
video, subtitles and GUI as separate layers (D11).

Layers, per-eye passes (`SEPARATE_EYES`), `SetRenderLayer`, buffer age 0,
the stereo fast path and the debug layer are all in `CWinSystemOpenXR` and
the output, so they carry over unchanged once the target switch exists.

### 3.3 Backends, one per platform (separate PRs)

The window system owns the GL context and must pass it to the session, so
there is one backend class per platform rather than one generic one. The
shared part is a small mixin (or composition member) holding the
`CXrOutput` and the lifecycle calls now in `CWinSystemOpenXR`
(`UpdatePlacement`, `UpdateAutoPause`, `TryRecover`, gamepad bus, video
sync, latency, refresh rate). Today those are bound to the Win32 class.
PR A moves them into `CXrBackendCore`, a member of the window system.

| Order | Backend | Base class | Why this order |
|---|---|---|---|
| 1 | Linux GL (`--vr`) | X11 GLX (`CWinSystemX11GLContext`) if the Frame runtime wants GLX; EGL via `XR_MNDX_egl_enable` otherwise | Testable on desktop Frame with no packaging |
| 2 | Android GLES | `CWinSystemAndroidGLESContext` | Quest; needs section 4 |
| 3 | Flatpak aarch64 | the Linux backend | Packaging only, once 1 works on the Frame |

The platform choice for 1 is made after the Frame spike, not before.

## 4. Android specifics (PR sequence after Linux)

From the FINDINGS recon, none of it verified on a device:

1. Loader: build `libopenxr_loader.so` for the NDK, bundle it in the APK,
   call `xrInitializeLoaderKHR` (JavaVM + activity) before instance
   creation, enable `XR_KHR_android_create_instance` and pass
   `XrInstanceCreateInfoAndroidKHR`. `CXrApiLoader` gets an Android loader
   name and init hook.
2. Manifest: separate activity or build variant with
   `android.hardware.vr.headtracking` (`required="false"`), the
   `org.khronos.openxr.intent.category.IMMERSIVE_HMD` category and the
   runtime-broker `<queries>`. Phone and TV manifests stay as they are.
3. Startup: XR mode must not wait for `CXBMCApp::surfaceCreated`; it creates
   a surfaceless or pbuffer EGL context instead of
   `CWinSystemAndroidGLESContext::CreateSurface`.
4. Video: force `CRendererMediaCodec` (SurfaceTexture to GLES);
   `CRendererMediaCodecSurface` cannot reach a swapchain.
   `XR_KHR_android_surface_swapchain` stays a later, gated optimization.
5. `CPeripheralBusOpenXR` registration becomes platform-neutral (it is under
   `WIN32` today).

## 5. Build

- `windowing/openxr/CMakeLists.txt`: the `WIN32` block becomes per-platform
  source lists; the neutral output joins the common list.
- `tools/depends/target/openxr/Makefile` for the autotools flow is needed by
  Linux and Android builds (already listed as not done).
- `XR_USE_PLATFORM_*` defines are set per backend source only, never
  globally, so OFF builds and other platforms are unaffected.

## 6. Spikes that gate the work (no production code)

| # | Question | Decides |
|---|---|---|
| S1 | Which OpenXR runtime and graphics extensions does a native Linux app on the Frame see (GL, Vulkan, EGL)? | Linux backend base class (GLX, Wayland or EGL) |
| S2 | How many sites rebind framebuffer 0 in the GL/GLES render and video paths, and which can be reached while an external FBO is the target? | PR B approach (a) or (b) |
| S3 | Does Frame accept `XR_KHR_opengl_enable` on X11 and `XR_MNDX_egl_enable` on EGL with Kodi's context attributes? | Whether desktop testing needs GLX or EGL |
| S4 | Quest: loader init from Kodi's NativeActivity, and whether an immersive activity can run without `surfaceCreated` | Android startup design |

S2 is done (FINDINGS, "Phase 7 spike S2": 5 call sites in 3 files, approach
(a)). S1 and S3 are done on the Frame (FINDINGS, "Phase 7 spikes S1 and S3"):
GLX, EGL desktop GL and EGL GLES all work with SteamVR; Wayland does not
reach READY. S4 needs a Quest.

## 7. Proposed PR sequence

1. **PR A**: `CXrOutput` split and lifecycle extraction. Windows behaviour
   identical.
2. **PR B**: GL/GLES framebuffer redirect hooks and GL binding class
   (`XrGraphicsBindingGL`), with unit tests for format choice. Needs S2.
3. **PR C**: Linux backend and desktop Frame test notes. Needs S1, S3.
4. **PR D**: Android loader, manifest variant, startup, GLES binding. Needs S4.
5. **PR E**: Flatpak manifest and arm64 build.

Each PR stays independently reviewable and is gated by `ENABLE_OPENXR`.

## 8. Decisions needed

1. Approve the `CXrOutput` extraction (PR A) instead of a parallel GL output.
2. Linux first, Android second (this proposal), or Android first.

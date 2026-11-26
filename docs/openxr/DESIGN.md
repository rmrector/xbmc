# OpenXR — Design Decisions

Status: draft, pre-RFC. Companion to `FINDINGS.md`. Scope rules come from
`AGENTS.md`: small independently reviewable changes, no speculative
abstraction, architecture agreed before large implementation.

## 1. Decisions so far

| # | Decision | Rationale |
|---|---|---|
| D1 | Windows/D3D11 first; XR core graphics-API-agnostic | Primary use is PC streaming to the headset; best tooling. |
| D2 | `ENABLE_OPENXR` default OFF via explicit `option()` (not `core_optional_dep` AUTO) plus `FindOpenXR.cmake` | `core_optional_dep` defaults to AUTO, which would silently enable it. |
| D3 | OpenXR is a new `CWinSystemBase` backend, selected explicitly (e.g. `--windowing=openxr` or a setting), never auto-selected over the desktop backend | Zero impact when disabled. |
| D4 | Backend supplies its own `GetVideoSync` driven by `xrWaitFrame` | Base default returns `nullptr` (no sync). |
| D5 | GUI rendered offscreen via the existing `BeginGuiComposite/EndGuiComposite/CompositeGui` seam where possible | Already exists, upstream-accepted pattern. |
| D6 | Video and GUI submitted as separate quad layers | Compositor resampling; per-eye layers. |
| D7 | Stereo output modelled as a per-eye target, not by reusing `HARDWAREBASED` | Stereo today is two GUI passes into split viewports. |
| D9 | XR backend is selected only by the `--vr` command-line flag (maps to the `openxr` windowing name) | Never auto-selected; settings UI deferred to Phase 5. |
| D10 | The DX XR backend renders into swapchain images by redirecting `DX::DeviceResources` backbuffer/RTV to the acquired image, not by an offscreen copy | Renderers (incl. Phase 4 video) keep calling `GetBackBuffer()`; no extra copy per frame. |
| D11 | While video is drawn in the GUI pass, video, subtitles and GUI are drawn into three swapchains and submitted as three quad layers, each `0.1 m` nearer than the one behind and the same size | Gives depth between them; the split points are `CWinSystemBase::SetRenderLayer` calls in `CRenderManager::Render`, a no-op on every other backend. |
| D8 | XR input works around the pointer-hiding behaviour; no core change to `CMouseStat`/`CJoystickMonitor` | Keeps the first input PR out of core input code. Revisit only if the workaround proves insufficient. |
| D12 | XR input is a virtual joystick on a new `CPeripheralBus`, using the default controller profile and `gamepad.xml`; it requires the `peripheral.joystick` add-on, as Android does | Smallest change; no core input rework. Mouse handling is left as is. |
| D13 | v1 interaction profiles: `/interaction_profiles/valve/frame_controller_valve` and `/interaction_profiles/oculus/touch_controller` | Steam Frame and basic Quest layout. SteamVR remaps Touch bindings onto the Frame when no native binding exists. |
| D14 | Keep the virtual joystick bus (D12); remove the duplicated tables. One action table of default-controller feature names and types is the source for the OpenXR action names, the driver indexes (table order) and the button map. | The bus gives game ports the controller for free (`CAgentInput` only discovers peripherals); the enum, `slot` and `BUTTON_FEATURES` tables only undo each other. |
| D15 | Suggested bindings are XML data: one file per interaction profile in `system/openxr/bindings/`, each binding mapping one OpenXR input path (unique within the file) to a target. A user file in `special://userdata/openxr/bindings/` replaces the system file for the same profile; there is no merging. Bindings are grouped by target `type` and `id`; v1 implements only `controller` / `game.controller.default` (controller features). Applied at session start | Quest has no runtime remapping, so this is the only way to change which physical input drives a feature; a new headset needs no code change. Whole-file replacement keeps the rules simple: copy, edit, done. Naming the target type leaves room for other targets (such as Kodi actions) without a format change. Feature to Kodi action stays in keymap XML. Phase 6. |
| D16 | The XR reference clock ticks once per `xrWaitFrame` return, counting vblanks from the change of predicted display time divided by the display period; the tick time is the host counter at the return | Same shape as the Android Choreographer sync; skipped frames show up as extra vblanks. The headset rate comes from the period, not from the desktop monitor. |
| D17 | `GetDisplayLatency` is the time from the wait return to the predicted display time minus one period, smoothed; unknown (negative, so Kodi's fallback applies) when `XR_KHR_win32_convert_performance_counter_time` is missing | The one period is what a desktop vblank tick already implies. `GetFrameLatencyAdjustment` is left at 0. |
| D18 | Screen width and distance are settings (centimeters, `videoscreen.xrscreenwidth` / `videoscreen.xrscreendistance`), registered only when `HAVE_OPENXR` (`have_openxr` condition); read each presented frame | Smallest settings surface for v1. Curvature and dimming are not built (see 1f). |
| D19 | Playback is paused on the edge where the session stops being visible (headset removed, another app in front) and resumed on the way back only if this paused it | Level-triggered pausing would fight the user. Video only; audio is left alone. |
| D20 | A lost session is recreated with doubling delays (1 s to 16 s, ten failures); a lost instance is recreated first and only accepted when the runtime still requires the same adapter. An exit requested by the runtime is not recovered | Failure ends in the desktop window, as before. |
| D22 | Every placement value is a setting in the VR category (`videoscreen.xr*`, in cm, % or degrees): the video's width and distance, the subtitle and GUI offsets (each nearer than the video by its own amount), the statistics layer's width, distance and tilt, and the skin depth strength (`k`). `CXrBackendCore::UpdatePlacement` reads them into an `XrPlacement` each presented frame | Replaces the constants in `XrD3D11Output.cpp`; defaults keep the previous look (subtitles 10 cm, GUI 20 cm, `k` 0.3). |
| D21 | VR statistics (compositor and headset details, frame rates, resolution, CPU) are drawn on their own quad layer (`XrLayerKind::STATS_PANEL`) lying on the floor in front of the screen, by the backend each time it presents and not by the player; it is on or off by `videoscreen.xrstats` and works in menus as well as during playback | Debug text over the picture is unreadable and a layer beside the screen existed only during video. The player's own debug overlays stay in the picture, as on desktop. |

## 1a. Phase 1: stereo output (D7 detail)

Finding: any `RenderStereoMode` other than OFF already gives two GUI
passes (`CApplication::Render`), `SetStereoView` reaches
`CRenderSystemBase::SetStereoMode(mode, view)` on each pass, and
`CBaseRenderer::ManageRenderArea` crops the SBS/TAB source per view from
the content flags, independent of the GUI mode. Only `SPLIT_*` touches
viewports. So a backend that wants one target per eye needs only a mode
that selects none of the existing per-mode behaviour.

Change: `RenderStereoMode::SEPARATE_EYES = 101`, placed outside `COUNT`
so settings, JSON-RPC and the stereo dialog (all iterate `0..COUNT` and
gate on `SupportsStereo`) are untouched. `CRenderSystemBase::SupportsStereo`
returns false for it by default; the XR backend sets it on the graphics
context directly and overrides `SetStereoMode` to bind the eye's target.
No localized string is needed because it is never listed.

Follow-ups: the camera parallax offset in
`CGraphicContext::UpdateCameraPosition` applies to any non-OFF/MONO mode;
the XR GUI uses it (see 1c). DX11 `BeginRender` has stereo-mode branching
that the XR backend bypasses.

## 1b. Phase 2: XR core (`xbmc/windowing/openxr/`)

Namespace `KODI::WINDOWING::OPENXR`. Built only when the `kodi::OpenXR`
target exists.

| Piece | Role |
|---|---|
| `IXrApi` | Dispatch over the post-instance calls the core uses (session, events, frame, swapchain). Graphics enumeration and instance creation are left out until a consumer needs them (Phase 3). |
| `CXrApiLoader` | `IXrApi` over the Khronos loader, dlopen/LoadLibrary at runtime, nothing linked. `Load()` fails cleanly when no loader is installed. |
| `CXrSessionStateMachine` | Pure event -> action mapping (BEGIN on READY, END on STOPPING, DESTROY on EXITING / LOSS_PENDING / instance loss) plus visible/focused/lost flags. |
| `CXrFrameLoop` | One wait/begin/end cycle. A begun frame is always ended, with zero layers when `shouldRender` is false. Exposes predicted display time/period for the future `GetVideoSync`. |
| `CXrSwapchain` | Owns the handle, tracks acquire/release so release runs exactly once, including on destroy. |
| `CXrSession` | Owns the session; drains events, runs frames, tears down on session/instance loss and allows `Create()` again. |

Build: `ENABLE_OPENXR` is forced to OFF by default (explicit cache
default before `core_optional_dep`); `FindOpenXR.cmake` provides the
Khronos headers (`OpenXR::headers`); the internal build also builds the
loader DLL into `BuildDependencies/<arch>/bin` so the Windows install
step ships it next to the executable (Windows has no system loader). Internal build from
`tools/depends/target/openxr/OPENXR-VERSION` (SDK 1.1.65, SHA512 pinned).
The archive is fetched from GitHub; upstream would mirror it on
mirrors.kodi.tv.

`CXrOutput` (Phase 7, PR A) holds everything of the former `CXrD3D11Output`
that is not D3D11: instance and session creation, input, the layer table,
swapchains, frame submission and recovery of the session. A subclass supplies
the `IXrGraphicsBinding`, the graphics requirements query, optional
extensions and the conversion of runtime time to the host counter.
`CXrD3D11Output` keeps the adapter, the texture cast and the Win32 time
conversion. Swapchain images cross the binding as `XrImageHandle`
(`uintptr_t`: a texture pointer for D3D11, a texture name for GL).
`CXrBackendCore` is what every XR window system does around the output and is
owned by it as a member (the window systems already derive from a platform
class): keep-alive thread and its lock, frame timer and video sync, placement
settings, auto-pause, recovery pacing (the recover call itself stays in the
backend, it is device specific), gamepad toggle and the debug strings.
`CWinSystemOpenXR` keeps only the D3D11 and Win32 parts: backbuffer attach,
layer switching, per-eye handling and the desktop foreground window.

Instance loss: the core flags it and destroys the session. Recreating the
instance belongs to the future backend owner, not `CXrSession`.

## 1c. Phase 3: D3D11 binding and GUI quad (implemented; hardware verification pending)

Landed: `IXrApi` gained swapchain format/image enumeration, `GetSystem`,
reference spaces and `GetProcAddress`; `ComputeGuiQuad` (pure quad
placement); `IXrGraphicsBinding` and the D3D11 binding (requirements
query, format choice, image enumeration); `DeviceResources::
AttachExternalBackBuffer/DetachExternalBackBuffer`.

Swapchain format: an sRGB format is preferred and the GUI is written
through the UNORM view (`GetD3D11RenderViewFormat`), so the compositor
decodes Kodi's gamma-encoded output. This needs the runtime to hand out
typeless or otherwise cast-compatible textures; unverified, check on
SteamVR in the backend step (`AttachExternalBackBuffer` returns false if
the view cannot be created). The external texture must match the output
size, so the backend sets the window/GUI resolution to the XR GUI size.

Backend (`CWinSystemOpenXR`, `CXrD3D11Output`): derives from
`CWinSystemWin32DX`, registered as `openxr` only when `--vr` was given
(never a fallback). The device is created on the runtime's adapter
(`DeviceResources::LockAdapter`). `BeginRender` acquires a swapchain image
and attaches it as the backbuffer; `PresentRenderImpl` executes the command
list, releases the images, then runs wait/begin/end with the layers below
(LOCAL space, 2 m ahead, 3.2 m wide: placeholders until Phase 5
settings). Rendering happens before `xrWaitFrame`, which paces the loop.
The swapchain follows the output size and is recreated when it changes.
The desktop window is not presented while a session runs, and is used
normally when no runtime or session is available. Session destruction by
the runtime abandons the swapchain and space handles instead of destroying
them.

Layers (D11): `CRenderManager::Render` calls `SetRenderLayer` with video,
subtitles and GUI, in the order it draws them, only when the renderer draws
in the GUI pass, full screen or not. The backend switches the backbuffer to
that layer's image and clears it: opaque black for the video, transparent
for the rest. When the video is not full screen the GUI layer already holds
the window drawn so far, so only the video's rectangle is made transparent
instead of clearing it. Subtitle and GUI layers use
`BLEND_TEXTURE_SOURCE_ALPHA`; the DX GUI blend state (`SrcBlendAlpha ONE`,
`DestBlendAlpha INV_SRC_ALPHA`) already writes premultiplied alpha, so the
unpremultiplied flag is not set. Otherwise only the GUI layer exists. Layers
not drawn in a frame are left out of the submitted frame. Screen captures
taken from the backbuffer see only the layer that is attached at that time.

Per-eye GUI (skin depth, GUI side): while a session runs the backend
keeps the graphics context in `SEPARATE_EYES` (re-asserted in
`PresentRenderImpl`, before `Flip` compares modes, so the stereo manager
cannot flip it; restored to OFF when no session runs). `CApplication::
Render` then runs its existing left/right loop. Deviation from the plan:
each eye has its own swapchain per layer instead of one double-width
swapchain, because the D3D11 depth buffer is sized to the output and must
be at least as large as the render target. `SetStereoMode(SEPARATE_EYES,
view)` re-attaches the GUI image of that eye (`m_eye`), so viewports,
`GetResInfo` (which only halves for `SPLIT_*`) and `StereoCorrection` are
untouched. A layer drawn in both passes is submitted as two quads with
`eyeVisibility` LEFT/RIGHT (`ChooseEyeQuads`, pure); otherwise one BOTH quad
from the left image.

Fast path: `CGraphicContext` records whether any control pushed a non-zero
stereo factor (`StereoFactorUsed`, set in `SetStereoFactor`). If the left
pass used none, `CApplication::Render` skips the right pass. Because a
skipped region would hide a control with depth, the backend reports buffer
age 0 while rendering to the headset, so every GUI pass is a full redraw
(also required because swapchain images return in no fixed order).
Costs: no partial redraws while in XR (Phase 8 power work).

Depth magnitude and the forced right pass for stereoscopic video were
completed in Phase 4 (1e).

Not done: verification on SteamVR/Frame (validation layer, frame time at
90 Hz, sharpness, depth comfort), `xrWaitFrame` timing feeding
`GetVideoSync` (Phase 5), session-exit handling beyond falling back to the
desktop window (Phase 5), `--vr` help text (the help string is not
conditional on `HAVE_OPENXR`).

## 1d. Input actions and binding log (first input step)

`CXrInput` creates the `kodi_gamepad` action set (booleans for the face
buttons, menu/view, d-pad, shoulders and stick clicks; floats for the
triggers; vector2 for the sticks), suggests bindings from the table in
`XrInputBindings.cpp` and attaches it to the session. Profiles: the Frame
(`XR_VALVE_frame_controller_interaction`, enabled only when the runtime
offers it) and Oculus Touch. Actions are synced only while the session is
focused. `CXrInput::ReadState()` returns an `XrGamepadState` snapshot
(14 buttons, two triggers, two sticks; inactive actions read as neutral,
analog values clamped).

`CPeripheralBusOpenXR` (D12, in `windowing/openxr`, registered in
`CPeripherals::Initialise` under `HAVE_OPENXR`; `PERIPHERAL_BUS_OPENXR` is
the last enum value so builds without the define keep the same values)
exposes one joystick, `openxr/gamepad`, while a session runs. The backend
adds it when the session is running and removes it afterwards. While the
session is focused `CXrD3D11Output::ProcessEvents` syncs, reads the state
and hands it to the bus; losing focus or the session sends a neutral state
so nothing stays pressed. The bus turns state differences into
`OnButtonMotion` / `OnAxisMotion` calls and one `OnInputFrame` per update
(`GetDriverChanges`, pure).

Driver layout: buttons in `XrGamepadButton` order; axes left trigger, right
trigger, left stick x/y, right stick x/y. Stick y is positive up, so the
button map binds UP to the positive semiaxis of y (the Android bus does the
opposite because Android reports y down). The default controller map is:
A/B/X/Y, menu to start, view to back, d-pad, bumpers, thumb clicks, triggers
and sticks. `CPeripheralBusOpenXR::InitializeButtonMap` only runs when the
`peripheral.joystick` add-on has no stored map for the device.

Logging is the way to confirm a device: the enabled extensions, the result
of each suggestion, then on every `XrEventDataInteractionProfileChanged`
the active profile of `/user/hand/left`, `/user/hand/right`, `/user/head`
and `/user/gamepad`, and for each action its bound source paths with the
runtime's localized names. The runtime reports the profile it chose among
those we suggested, so a controller we suggest no bindings for is not
listed. Dpad binding for Touch (`XR_EXT_dpad_binding`) is not used yet.

Planned (D14, D15; Phase 6): the paragraphs above describe the first
input step. The action table moves to feature names with derived driver
indexes, and the profile binding tables move to XML with a user override;
see the plan's 4.8 and Phase 6.

## 1e. Phase 4: stereo video and physical skin depth (implemented; hardware verification pending)

Deviation from the plan: no per-eye UV rect or squeezed-aspect math. With
per-eye swapchains (1c) `CBaseRenderer::ManageRenderArea` already crops
SBS/TAB per view, applies the cadence (eye swap) and keeps the aspect, so
the video layer rendered once per eye is already correct. Half-SBS/TAB
need nothing extra for the same reason. Adding pure UV/aspect functions
would duplicate that logic.

Stereo video: `CRenderManager::Render` marks the graphics context
(`SetStereoFactorUsed`) when the picture's stereo mode maps to SBS/TAB, so
the right pass is not skipped by the fast path. The video layer then
shows up in both passes and is submitted as two eye-visibility quads
(`ChooseEyeQuads`); 2D video keeps one BOTH quad.

Skin depth: `UpdateCameraPosition` asks the backend
(`CWinSystemBase::GetSeparateEyesShift`, default 0) for the left eye shift
in pixels when the mode is `SEPARATE_EYES`; other modes keep the
strength-based path. `ComputeGuiShiftPixels` (pure) implements
`e * (1 / (1 - d*k) - 1) / meters_per_pixel` with `k = 0.3` and `d*k`
clamped to 0.75 on the near side. `e` is half the distance between the
views of `xrLocateViews` (`IXrApi::LocateViews`), refreshed each submitted
frame; it starts at 32 mm and a failed or invalid locate keeps the last
value. Quad width and distance are still the Phase 3 placeholders. The
strength setting is not used in XR.

Not done: 3D to 2D conversion, a setting for `k`, verification on
SteamVR/Frame (comfort of depth values, 24p SBS/TAB test files, OSD over
video).

## 1f. Phase 5: sync, settings, lifecycle, debug (implemented; hardware verification pending)

Sync (D16, D17): `CXrFrameClock` (pure) turns display times into vblank
counts; `CXrFrameTimer` carries them from the thread that submits frames
(render or keep-alive) to `CVideoSyncOpenXR`, which `GetVideoSync` returns
while a session exists. The sync returns when the headset rate changes so
the reference clock sets itself up again with the new rate. `CXrFrameLoop`
records the host counter when `xrWaitFrame` returns
(`XrFrameTiming::hostTimeAtWait`). `XR_KHR_win32_convert_performance_counter_time`
is enabled when offered and converts the predicted display time for the
latency.

`CGraphicContext::GetFPS` asks the backend first
(`CWinSystemBase::GetDisplayRefreshRate`, default 0 = use the resolution), so
on the XR backend render pacing and the latency fallback use the headset rate
from `xrWaitFrame`, also when the headset is streamed from a PC. It returns 0
until the first frame, then the desktop rate applies.

Not done: the headset rate is not switched to match the video
(`XR_FB_display_refresh_rate`). The judder criterion of the plan is therefore
unverified.

Settings (D18): width 50 to 1000 cm (default 320), distance 100 to 1000 cm
(default 250), in the display category. Curvature needs a cylinder layer
(`XR_KHR_composition_layer_cylinder`), which the Steam Frame runtime does
not list. Dimming has nothing to dim: the Windows-streamed runtime reports
only the opaque blend mode (the native Linux runtime also offers alpha
blend, see FINDINGS). Both wait for a runtime that offers them.

Lifecycle (D19, D20): `CXrAutoPause` and `CXrRecoveryPolicy` are pure and
unit tested; `CWinSystemOpenXR` applies them after each presented frame.
Recreating a session keeps the callbacks of `CXrD3D11Output`; the input
objects and swapchains are created again with the session.

Statistics (D21): `CXrBackendCore::GetStatsPanelLines` collects the figures and
`FormatStatsPanel` (pure) turns them into five lines: runtime and system,
the headset line (rate, latency, IPD, session state), frames shown by the
compositor with interval average, maximum and missed display periods, Kodi's
render rate and time (`CXrRateMeter`, measured from `BeginRender` to present,
so without the wait for the compositor) with CPU use from `CCPUInfo`, and
the recommended eye size with the interface size and layer count. The
backend redraws the panel four times a second through `CDebugRenderer`
and in between the last image stays submitted. The video debug info on this
backend still describes the headset instead of the desktop swapchain.

Placement: `ComputeFloorQuad` (pure) lays the quad flat with its top edge away
from the viewer, so text at the bottom of the image is nearest. The near edge
is `videoscreen.xrstatsdistance` in front of the screen's plane, the width and
the tilt (0 flat, 90 upright facing the origin) are settings. The layer uses a
`LOCAL_FLOOR` space when `XR_EXT_local_floor` is offered; otherwise the floor
is assumed 1.6 m below the `LOCAL` origin. Neither the extension nor the
text's legibility has been checked on a device; the text is drawn at the GUI
resolution, so the default width is 2 m.

## 1g. Phase 7, PR B: GL/GLES binding and default framebuffer

`CXrGraphicsBindingGL` (`Api::GL` or `Api::GLES`) is the `IXrGraphicsBinding`
for `XR_KHR_opengl_enable` / `XR_KHR_opengl_es_enable`: image handles are
texture names, the requirements query is `xrGetOpenGL[ES]GraphicsRequirementsKHR`.
The platform session binding (GLX, EGL, Android) holds the window system's
context, so the window system builds it and passes it with
`SetSessionBinding()` (PR C, D). Swapchain format: `SRGB8_ALPHA8`, then `RGBA8`;
formats without alpha are refused because the compositor blends the GUI and
subtitle layers. `openxr_platform.h` needs `EGLenum` once the GLES API is
enabled, so the header includes `<EGL/egl.h>` or, where there is none
(Windows), declares the typedef.

Approach (a) of the proposal: `CRenderSystemBase::GetDefaultFramebuffer()`
returns 0 and the five sites that bound framebuffer 0 as "the screen"
(`CFrameBufferObject` x3, `CShaderTextureGL/GLES::UnbindFBO`) bind its result.
An XR backend overrides it to return the FBO of the current swapchain image.
No behaviour change on any existing backend.

Not in this PR: the per-image FBOs, the shared depth/stencil renderbuffer and
the override itself. They need a window system that owns a GL context and are
added with the first backend (PR C), where they can run.

## 1h. Phase 7, PR C: Linux X11 GLX backend

`CWinSystemOpenXRX11` derives from `CWinSystemX11GLContext`, is registered as
`openxr` by `--vr` (never a fallback) and, when built with GLX, makes `--vr`
select the GLX interface, because the session binding is
`XrGraphicsBindingOpenGLXlibKHR` (EGL would need `XR_MNDX_egl_enable`, a later
backend). Built only when the X, GLX and OpenGl targets exist.
`CXrGLXSessionBinding` fills the binding from the window's context; the
framebuffer configuration is the one whose visual is the window's, because
Kodi creates its context from the visual.

`CXrGLOutput` is the GL part of `CXrOutput` (requirements, optional
`XR_KHR_convert_timespec_time`, whose clock is the one `CurrentHostCounter()`
reads on Linux). `CXrGLTargets` creates one framebuffer per swapchain image
and one shared depth/stencil renderbuffer, resized in place when the images
change size. The backend overrides `CRenderSystemBase::GetDefaultFramebuffer()`
to return the framebuffer of the current layer and eye (0 otherwise), so the
five sites of PR B land on the headset image. Layer and eye switching mirror
the D3D11 backend. Because the depth buffer is shared, every switch to
another layer clears depth (and colour, except when the GUI continues over a
windowed video or after the debug layer).

Differences from the D3D11 backend:
- `SetStereoMode(SEPARATE_EYES)` does not call the GL base version, which
  selects `GL_BACK`.
- There is no keep-alive thread: it would submit frames from a thread the GL
  context is not current on, which is unverified. The headset shows nothing
  while the render thread is blocked, e.g. loading the skin.
- The statistics panel is drawn the same way as on D3D11, through the GL
  `CDebugRenderer`; not yet seen on a device.
- Swapchain format is `SRGB8_ALPHA8` and `GL_FRAMEBUFFER_SRGB` stays off, so
  the compositor decodes Kodi's gamma-encoded output as on D3D11.
- A new GL context (`RefreshGLContext` with force, e.g. an output change)
  invalidates the session; not handled.

Not verified: everything above has not been compiled or run; it needs a
Linux build and a run on the Frame (`xr_gl_probe` proved only the session,
not Kodi's rendering).

## 2. Open decisions (need maintainer/user input)

- None open.

## 3. Layers and frame loop

As in the plan (video layer, GUI layer, optional subtitle layer; always
wait/begin/end; resubmit last images when the GUI or video did not change,
which is required because `CGUIWindowManager::Render()` may skip frames).

## 4. Timing

`xrWaitFrame` predicted display time/period feed the backend's
`GetVideoSync` and `GetDisplayLatency` / `GetFrameLatencyAdjustment`
overrides. No new latency class is needed.

## 5. Stereo

Input detection (`CStereoscopicsManager`, `CONF_FLAGS_STEREO_*`) is
unchanged. Only the output mapping is new. Per-eye UV rect and aspect math
are pure functions with unit tests.

## 6. Build

`cmake/modules/FindOpenXR.cmake`, `tools/depends/target/openxr/OPENXR-VERSION`,
`HAVE_OPENXR` define. Loader loaded so that its absence is handled
gracefully.

## 7. PR sequence

Unchanged from the plan, with input split out of PR 5 into its own PR
(pure math + tests first, injector second).

# OpenXR — Findings

Phase 0.1 tree recon. Tree: Kodi 22.0 RC2 (master). No OpenXR references exist
anywhere in the tree. Paths are relative to the repo root.

Status: names were gathered by read-only recon and spot-checked
(`MouseStat`, `WinSystem.h`, `RenderStereoMode`, `AppInboundProtocol`).
Re-verify any name before building on it.

## 1. Name mapping (plan -> tree)

| Plan term | Real name / location | Notes |
|---|---|---|
| Windowing abstraction | `CWinSystemBase` (`xbmc/windowing/WinSystem.h`) | Backends register via `CWindowSystemFactory::RegisterWindowSystem` from a `CPlatform*` class (e.g. `platform/win32/PlatformWin32.cpp`). Selection: `CApplication::CreateGUI`, first backend that inits, or `--windowing=`. |
| Windows D3D11 backend | `CWinSystemWin32DX` = `CWinSystemWin32` + `CRenderSystemDX` (`windowing/windows/`) | UWP is a separate tree (`windowing/win10`). |
| Linux / Android backends | `windowing/{X11,wayland,gbm,linux,android}` | Android: `CWinSystemAndroidGLESContext`. |
| Render system | `CRenderSystemBase` (`rendering/RenderSystem.h`), `CRenderSystemDX/GL/GLES` | |
| GUI frame loop | `CApplication::Render()` (`application/Application.cpp`) -> `CGUIWindowManager::Render()` -> `CGraphicContext::Flip` -> `PresentRender` | GUI is drawn once, or twice (left/right) when a stereo mode is active. |
| `StereoModes` enum | **Does not exist.** `RenderStereoMode` / `RenderStereoView` (`rendering/RenderSystemTypes.h`) | `HARDWAREBASED` exists (DX11 stereo backbuffer only). |
| Stereo layout of video (SBS/TAB) | Strings (`"left_right"`, `"top_bottom"`, ...) -> `CONF_FLAGS_STEREO_MODE_SBS/TAB` + cadence flags (`VideoRenderers/RenderFlags.h`) | Not an enum. |
| Stereoscopic manager | `CStereoscopicsManager` (`guilib/StereoscopicsManager.cpp`) | GUI-level modes only. Filename detection: `DetectStereoModeByString` + regexes in `AdvancedSettings`. Container metadata: `DVDDemuxFFmpeg.cpp`. |
| Per-eye video crop | `CBaseRenderer::ManageRenderArea` (`BaseRenderer.cpp` ~320-345) | Renderer draws one eye's half per GUI pass. |
| Video renderers | `CRenderManager`, `CRendererFactory`; Windows `CWinRenderer` + `windows/RendererBase`, DXVA-HD; GLES `CLinuxRendererGLES`; Android `CRendererMediaCodec` (SurfaceTexture/EGL) and `CRendererMediaCodecSurface` | Windows renderers write to `DX::Windowing()->GetBackBuffer()` directly. |
| VideoSync | `CVideoSync` (`windowing/VideoSync.h`); provided by `CWinSystemBase::GetVideoSync(CVideoReferenceClock*)` | Per **windowing backend**. Win32 reuses `CVideoSyncD3D`. Base default returns `nullptr` (no sync). |
| Display latency | **No `CDisplayLatency`.** `CWinSystemBase::GetDisplayLatency()`, `GetFrameLatencyAdjustment()`, `CGraphicContext::GetDisplayLatency()`; applied in `RenderManager.cpp` ~1065; tables in `AdvancedSettings` `<video><latency>` | Windows overrides neither. |
| Refresh switching | `CResolutionUtils::ChooseBestResolution`, `CRenderManager::UpdateResolution`, setting `videoplayer.adjustrefreshrate` | |
| GUI-offscreen hook | `CWinSystemBase::BeginGuiComposite/EndGuiComposite/CompositeGui` | Only GBM GL/GLES override (HDR FBO). Best existing seam. |
| Android startup | `Main` (NativeActivity) + `XBMCMainView` SurfaceView; `CXBMCApp::surfaceCreated` builds the native window and posts `TMSG_DISPLAY_SETUP` | `android_main` in `platform/android/activity/`. |
| Optional dependency | `cmake/modules/FindX.cmake` + `tools/depends/target/x/X-VERSION`; `core_optional_dep` | Gives `ENABLE_X` as AUTO/ON/OFF. |
| Tests | `xbmc/*/test/` + `cmake/treedata/common/tests.txt` | `guilib/test/TestGUIWindowOnAction.cpp` has a fake winsystem/render-system harness. |

## 2. Corrections to the plan

1. `ENABLE_OPENXR` via `core_optional_dep` defaults to AUTO. Default-OFF needs an explicit `option()` or a default override. Decide in DESIGN.
2. Stereo is "GUI rendered twice into split viewports", not per-eye textures. Phase 1 must introduce a per-eye output target concept; it cannot just reuse `HARDWAREBASED`.
3. Windows swapchain is `DXGI_ALPHA_MODE_IGNORE`, but the DX11 blend state already writes alpha (`SrcBlendAlpha=ONE`), so premultiplied-ish alpha into a non-swapchain target is plausible. Verify in Phase 3.
4. Everything on the DX side assumes one `GetBackBuffer()`. Redirecting to XR swapchain images needs an indirection (or backbuffer swap).
5. `CGUIWindowManager::Render()` can skip drawing (dirty regions, `m_skipGuiRender`). The XR submitter must reuse the last image on idle frames (matches plan 4.4).
6. A new windowing backend must supply `GetVideoSync`, or video sync is disabled.
7. Plan name "VideoSync classes parallel to `CVideoSync`" is correct; "display-latency compensation" has no UI and no Windows implementation.

## 3. Phase 2 verification

- `ENABLE_OPENXR=ON ENABLE_INTERNAL_OPENXR=ON` configures on Windows
  (VS 2026); `build-openxr` downloads the pinned 1.1.65 archive, installs
  the headers into `project/BuildDependencies/x64/include/openxr`.
- Default configure reports `OPENXR enabled: No` and creates no OpenXR
  target.
- The 30 new gtest cases (`windowing/openxr/test`) pass when compiled
  standalone against gtest and the SDK headers, including `XrApiLoader.cpp`.
- Not done: a full ON build of libkodi/`kodi-test` through CMake (it would
  rebuild everything because `HAVE_OPENXR` is a global compile definition),
  the `tools/depends/target/openxr/Makefile` for the autotools depends
  flow (Linux/Android/macOS), CI jobs, and running `CXrApiLoader` against a
  real runtime.
- A headers-only install has no CMake package config, so
  `SEARCH_EXISTING_PACKAGES` only finds full SDK installs (e.g. distro
  `libopenxr-dev`); otherwise use `ENABLE_INTERNAL_OPENXR`.

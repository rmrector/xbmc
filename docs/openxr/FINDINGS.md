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

## 3a. Phase 3 per-eye GUI findings

- `CGraphicContext::GetResInfo` halves width only for `SPLIT_VERTICAL` (height
  for `SPLIT_HORIZONTAL`); `SEPARATE_EYES` needs no resolution handling.
- `DeviceResources::AttachExternalBackBuffer` requires the texture to match
  the output size and the depth view is sized the same, so a double-width
  swapchain would need a double-width depth buffer. Per-eye swapchains avoid it.
- `CWinSystemBase::GetBufferAge()` defaults to 2. With dirty-region rendering
  that assumes the target holds the frame from two presents ago, which a
  3-image swapchain (and layers acquired only on frames that use them) does
  not give. It also makes the "any control with depth" detection unreliable,
  since culled controls are not rendered. The XR backend returns 0.
- `CGraphicContext::Flip` applies a stereo mode change with
  `SetVideoResolution(.., true)` and `GUI_MSG_RENDERER_RESET`. The backend
  sets the mode before `Flip` compares so there is one transition, at
  session start.
- `CRenderSystemDX::ClearBuffers` in a non-OFF/MONO mode and the RIGHT view
  runs `FinishCommandList()` first. Harmless here (state is restored) and
  the clear lands on the right eye's own image.
- `lookandfeel.stereostrength` defaults to 5, so `<depth>` controls separate
  without configuration.

## 3b. Phase 4 findings

- Per-eye crop, eye swap (cadence) and aspect for SBS/TAB are done by
  `CBaseRenderer::ManageRenderArea` from the picture's stereo mode, using
  `GetStereoView()`, whatever the GUI stereo mode is. The plan's UV rect
  math is therefore not needed (DESIGN 1e).
- `GetFlagsStereoMode(std::string)` (`RenderFlags.cpp`) maps the picture's
  stereo mode string to flags; only `left_right`, `right_left`,
  `top_bottom` and `bottom_top` are non-zero.
- `UpdateCameraPosition` is the only place the skin depth factor becomes
  pixels; `factor` is the `<depth>` value, the existing shift is
  `factor * strength * scaleRes`.
- Built and run standalone (MSVC, gtest): 8 new `TestXrDisparity` cases
  pass. Not built: the full tree with the `WinSystem.h`/`GraphicContext`/
  `RenderManager` changes, and the new `LocateViews` loader path against a
  runtime.

## 3c. Phase 5 findings

- `CurrentHostCounter()` is the raw `QueryPerformanceCounter` value on
  Windows, so `xrConvertTimeToWin32PerformanceCounterKHR` results compare
  with it directly (no clock-domain conversion).
- `CWinSystemBase::GetDisplayLatency()` is documented in seconds but is used
  as milliseconds (`CRenderManager`, Wayland). The XR override returns
  milliseconds.
- `CVideoReferenceClock` restarts its sync when `Run()` returns, and reads
  the rate again through `GetFps()`. That is how a headset rate change is
  picked up.
- `GetDebugInfo()` of the Windows backends describes the desktop swapchain,
  so the XR backend overrides it to describe the headset.
- The statistics panel is drawn by the backend at present time, not through
  `CRenderManager`, so it works outside video playback. It must not call
  `CXrBackendCore::GetDebugStats` there: `OnPresent()` holds the same mutex.
- The Steam Frame extension list has no `XR_KHR_composition_layer_cylinder`
  and the Windows-streamed runtime reports only the opaque blend mode, so
  screen curvature and background dimming cannot be built against it. The
  native Linux runtime on the Frame differs (see spikes S1/S3).
- `CGraphicContext::GetFPS()` comes from the desktop resolution entry and
  is used for render pacing, seek speed, GUI animation timing and the latency
  fallback. It now defers to `CWinSystemBase::GetDisplayRefreshRate()`
  (DESIGN 1f). Callers (`RenderManager`, `SeekHandler`, `GUIImage`,
  slideshow) need no change. Not compiled in a full tree build yet.
- Auto-pause assumes the runtime reports a removed headset as a session
  state below VISIBLE. Unverified on SteamVR and the Frame;
  `XR_EXT_user_presence` (listed by the runtime) is the alternative.

## 4. Input recon (virtual joystick, no mouse)

| Plan term | Real name / location | Notes |
|---|---|---|
| Virtual joystick peripheral | A new `CPeripheralBus` subclass producing `CPeripheralJoystick` devices; precedent `CPeripheralBusAndroid` (`platform/android/peripherals`) | Buses are instantiated in `CPeripherals::Initialise` (`peripherals/Peripherals.cpp` ~116-130) under `#if` per platform; needs a `PeripheralBusType` value in `peripherals/PeripheralTypes.h` and its string conversions. |
| Feeding input | `CPeripheralJoystick::OnButtonMotion/OnAxisMotion/OnHatMotion` then `OnInputFrame()` once per poll | Android bus does this from `ProcessEvents()` (`PeripheralBusAndroid.cpp` ~205-236). Axis deadzone filtering and `IsControllerEnabled` gating happen inside `CPeripheralJoystick`. |
| Button map | `IButtonMap`; built-in buses fill it in `CPeripheralBus::InitializeButtonMap` (Android: `CAndroidJoystickState::InitializeButtonMap`, default controller only) | Maps driver indexes to `GAME::CDefaultController` features (`FEATURE_LEFT_STICK`, `FEATURE_LEFT_TRIGGER`, ...). Called only from `CAddonButtonMap::Load`, and only when the add-on has no stored features. |
| Controller profile | `game.controller.default` (`GAME::DEFAULT_CONTROLLER_ID`) | `JoystickMonitor` and `CKeymapHandling` use it. |
| Default keymap | `system/keymaps/gamepad.xml` | Already maps A/B/X/Y, start/back, dpad, left/right analog triggers, thumb buttons and right stick (seek/volume) per window. No XR keymap file is needed for a first version. |
| Mouse mode | `CMouseStat` (`input/mouse`), `CInputManager::OnEvent` (XBMC_MOUSE*) -> `ProcessMouse` | `ProcessMouse` returns early unless `CMouseStat::IsActive()`, which requires `IsEnabled()`. Win32 events reach it via `CWinEventsWin32` -> `appPort->OnEvent`. |
| `CJoystickMonitor` | `input/joysticks/JoystickMonitor.cpp` | `AcceptsInput` is true only in the screensaver, so normal joystick input does not touch mouse state; `ProcessMouse` deactivates the mouse on any non-mouse action. |

Findings that affect the design:

1. **The joystick path needs the `peripheral.joystick` add-on.** `CPeripheralJoystick::InitialiseFeature` only creates the button map, deadzone filter, keymap handling (`m_appInput`) and joystick monitor when `GetAddonWithButtonMap` finds an add-on; otherwise it logs "No button mapping add-on" and the device produces no actions. The add-on stores the (auto-generated) button map under `userdata/addon_data`. Android has the same dependency. The add-on is not in this tree and not in the local build or profile.
2. **Mouse handling is left unchanged.** The XR input path never emits mouse events and does not touch `CMouseStat` or `CInputManager` mouse state.
3. **Steam Frame profile** (from Valve's Steam Frame input page, https://partner.steamgames.com/doc/steamhardware/steamframe/input). Request `XR_VALVE_frame_controller_interaction` before suggesting bindings; profile path `/interaction_profiles/valve/frame_controller_valve`. The pinned 1.1.65 headers do not contain the Valve extension, so the string is defined locally. `IXrApi` has no action functions yet.
   - Right hand, under `/user/hand/right/input/`: `a`, `b`, `x`, `y`, `menu`, `system`, `bumper`, `squeeze`, `trigger`, `thumbstick`, each with `/click` and `/touch` booleans; `squeeze/value` and `trigger/value` float; `thumbstick` vector2f (`/x`, `/y` float); `grip/pose`, `aim/pose`; `output/haptic`.
   - Left hand: the same minus `a/b/x/y/menu`, plus a physical d-pad (`dpad_up`, `dpad_down`, `dpad_left`, `dpad_right`, each `/click` and `/touch`) and `view`.
   - The page does not mention `XR_EXT_dpad_binding` or `XR_VALVE_analog_threshold`. The runtime lists both. The Frame has a real d-pad, so `dpad_binding` mainly matters for Touch and as a stick fallback.
   - Fallback: with no Frame binding, SteamVR uses a generic controller binding, then Oculus Touch, and remaps it to the Frame layout (Touch menu becomes View; Touch B/Y become all three top buttons). Touch-only suggested bindings therefore still work on the Frame.
   - The page does not describe how users override OpenXR bindings.

## Steam Frame OpenXR details

Here is the log output for running on PC streaming to the Steam Frame with SteamOS 0.4.5.

```
OpenXR: support built in, headers 1.1.65
OpenXR: 42 extensions: XR_KHR_vulkan_enable, XR_KHR_vulkan_enable2, XR_KHR_D3D11_enable, XR_KHR_D3D12_enable, XR_KHR_opengl_enable, XR_KHR_win32_convert_performance_counter_time, XR_EXT_win32_appcontainer_compatible, XR_KHR_binding_modification, XR_KHR_composition_layer_depth, XR_KHR_locate_spaces, XR_KHR_visibility_mask, XR_EXT_active_action_set_priority, XR_EXT_dpad_binding, XR_EXT_eye_gaze_interaction, XR_EXT_frame_composition_report, XR_EXT_hand_interaction, XR_EXT_hand_tracking, XR_EXT_hand_tracking_data_source, XR_EXT_hand_joints_motion_range, XR_EXT_hp_mixed_reality_controller, XR_EXT_local_floor, XR_EXT_palm_pose, XR_EXT_uuid, XR_EXT_user_presence, XR_EXT_view_configuration_views_change, XR_EXT_render_model, XR_EXT_interaction_render_model, XR_EXT_interaction_profile_battery_state_display, XR_FB_display_refresh_rate, XR_HTC_vive_cosmos_controller_interaction, XR_HTC_vive_focus3_controller_interaction, XR_HTC_vive_wrist_tracker_interaction, XR_MND_headless, XR_VALVE_analog_threshold, XR_META_performance_metrics, XR_VALVE_timing_utils, XR_META_recommended_layer_resolution, XR_HTCX_vive_tracker_interaction, XR_KHR_generic_controller, XR_VALVE_frame_controller_interaction, XR_VALVE_app_space_delta_pose, XR_EXT_debug_utils
OpenXR: runtime SteamVR/OpenXR 2.18.4
OpenXR: system "SteamVR/OpenXR : cv" vendor 0x28de, max swapchain 8192x8192, max layers 16, orientation tracking yes, position tracking yes
OpenXR: stereo view 0: recommended 2644x2644 (max 8192x8192), samples 1
OpenXR: stereo view 1: recommended 2644x2644 (max 8192x8192), samples 1
OpenXR: blend modes: opaque
...
OpenXR: swapchain 3840x2160, format 91, 3 images
```

---

Here are the extensions for running on the Frame without flatpak with SteamOS 0.4.5.
49 of them vs 42 streaming from PC.

```
runtime: SteamVR/OpenXR 2.18.2
system "SteamVR/OpenXR : cv" vendor 0x28de, max swapchain 8192x8192, max layers 16
view 0 recommended 1728x1728 max 8192x8192
view 1 recommended 1728x1728 max 8192x8192

XR_KHR_vulkan_enable
XR_KHR_vulkan_enable2
XR_KHR_opengl_enable
XR_KHR_convert_timespec_time
XR_KHR_opengl_es_enable
XR_MNDX_egl_enable
XR_KHR_binding_modification
XR_KHR_composition_layer_depth
XR_KHR_locate_spaces
XR_KHR_visibility_mask
XR_EXT_active_action_set_priority
XR_EXT_dpad_binding
XR_EXT_eye_gaze_interaction
XR_EXT_frame_composition_report
XR_EXT_hand_interaction
XR_EXT_hand_tracking
XR_EXT_hand_tracking_data_source
XR_EXT_hand_joints_motion_range
XR_EXT_hp_mixed_reality_controller
XR_EXT_local_floor
XR_EXT_palm_pose
XR_EXT_uuid
XR_EXT_user_presence
XR_EXT_view_configuration_views_change
XR_EXT_render_model
XR_EXT_interaction_render_model
XR_EXT_interaction_profile_battery_state_display
XR_FB_display_refresh_rate
XR_HTC_vive_cosmos_controller_interaction
XR_HTC_vive_focus3_controller_interaction
XR_HTC_vive_wrist_tracker_interaction
XR_MND_headless
XR_VALVE_analog_threshold
XR_META_performance_metrics
XR_VALVE_timing_utils
XR_META_recommended_layer_resolution
XR_FB_swapchain_update_state
XR_FB_foveation
XR_FB_foveation_vulkan
XR_FB_foveation_configuration
XR_META_foveation_eye_tracked
XR_META_vulkan_swapchain_create_info
XR_FB_space_warp
XR_EXT_frame_synthesis
XR_HTCX_vive_tracker_interaction
XR_KHR_generic_controller
XR_VALVE_frame_controller_interaction
XR_VALVE_app_space_delta_pose
XR_EXT_debug_utils
```

## Phase 7 recon: ARM64 Flatpak (Steam Frame) and Quest 2/3 APK

Read-only tree survey. Items marked (unverified) are from general OpenXR or
platform knowledge, not from this tree, and need a spike before use.

### Shared gap: the XR backend is D3D11-only

- `CWinSystemOpenXR` derives from `CWinSystemWin32DX`, and
  `windowing/openxr/CMakeLists.txt` adds the backend, `XrD3D11Output` and
  `XrGraphicsBindingD3D11` only under `WIN32`. The core (session, frame
  loop, swapchain, input, disparity) is API-neutral and already builds
  elsewhere.
- `IXrGraphicsBinding` is small (extension name, session binding, format
  choice). A GL and a GLES binding fit it.
- New work for both targets: a GL/GLES output (acquire image, bind an FBO as
  the render target, honour `SetRenderLayer` and per-eye `SetStereoMode`)
  and a backend class on top of `CWinSystemAndroidGLESContext` /
  the Linux GL contexts. This is the GL equivalent of D10 and is the bulk of
  the work.
- `XrApiLoader.cpp` loads `libopenxr_loader.so.1` on Linux. Android ships
  the loader inside the APK as `libopenxr_loader.so` (unverified).
- `tools/depends/target/openxr/` has only `OPENXR-VERSION`; there is no
  Makefile for the autotools depends flow (already listed in section 3).

### Quest 2/3 APK

Already in tree: Android depends and Gradle packaging
(`tools/android/packaging`, `tools/buildsteps/android`), `arm64-v8a`
(`configure.ac`), NDK 28c, minSdk 24, targetSdk 37, `APP_RENDER_SYSTEM=gles`.
Quest 2 and 3 are arm64 Android, so the ABI needs no new work.

To do:
1. OpenXR on Android: build the loader for the NDK and bundle it; call
   `xrInitializeLoaderKHR` with the JavaVM and activity before instance
   creation, and pass `XrInstanceCreateInfoAndroidKHR`
   (`XR_KHR_android_create_instance`); use `XR_KHR_opengl_es_enable` and an
   EGL context created for the runtime's reported GLES version (unverified).
   `XrApiLoader` and the instance creation in `XrD3D11Output.cpp` need an
   Android path.
2. Manifest (`AndroidManifest.xml.in`): today it requires landscape and
   lists touchscreen/leanback as optional. Needs
   `android.hardware.vr.headtracking` (`required=false`), the
   `org.khronos.openxr.intent.category.IMMERSIVE_HMD` category on the
   immersive activity, and `<queries>` for the OpenXR runtime broker
   (unverified); `<queries>` already exists. Use a separate activity or build
   variant so phone/TV behaviour is unchanged (plan Phase 7).
3. Startup: the native window and `TMSG_DISPLAY_SETUP` come from
   `CXBMCApp::surfaceCreated` (`XBMCApp.cpp`), and `Main` is a NativeActivity
   with an `XBMCMainView`. XR mode must start without a surface callback and
   create a surfaceless/pbuffer EGL context instead of
   `CWinSystemAndroidGLESContext::CreateSurface`.
4. Video: `CRendererMediaCodecSurface` draws on the activity's video view and
   cannot reach an XR swapchain. Force `CRendererMediaCodec`
   (SurfaceTexture to GLES) in XR. `XR_KHR_android_surface_swapchain`
   stays a gated later optimization.
5. Input/lifecycle: `CPeripheralBusOpenXR` is Win32-only today (needs a
   platform-neutral registration); Android pause/resume must follow session
   state. Quest controller profile is already covered
   (`oculus/touch_controller`).
6. Build/sign: the depends build needs a Linux host (WSL2 is fine). Sideload
   via `adb install`; store submission rules are out of scope (unverified).

### ARM64 Flatpak for Steam Frame

Already in tree: native aarch64 Linux is supported by `configure.ac`, and
`APP_PACKAGE` can be overridden for Flatpak builders (`Macros.cmake`). There
is no Flatpak manifest in the tree; the Flathub manifest lives outside it.

To do:
1. Spike first: which OpenXR runtime and extensions the Frame exposes to a
   native Linux app. The extension list in this file looks like a Windows
   runtime (it lists win32 extensions and no `XR_KHR_opengl_es_enable`).
   If the native runtime offers only `XR_KHR_opengl_enable` and Vulkan, the
   binding must be desktop GL, which on Linux needs an X11 (GLX) or Wayland
   binding struct, not EGL. Kodi has GLX contexts under `windowing/X11`
   and Wayland EGL contexts; XR would then need the GL context owned
   by the X11 backend. This decides the whole design.
2. Backend: `WinSystemX11GLContext`-derived (or Wayland) XR backend plus the
   GL output from the shared gap above. Registration goes in
   `PlatformLinux.cpp` behind `HAVE_OPENXR` and `--vr`.
3. Packaging: new Flatpak manifest (runtime `org.freedesktop.Platform`, GL
   extension, OpenXR loader as a module or runtime extension). Sandbox needs
   access to the runtime's `active_runtime.json` and IPC socket (unverified;
   depends on the runtime), plus X11/Wayland, DRI and audio.
4. Build host: cross-building aarch64 under qemu is slow for Kodi plus
   ffmpeg; prefer an arm64 runner or building on the Frame itself (Arch based;
   Flatpak is available, unverified).
5. Alternatives that avoid this: run the Windows build under Proton, or the
   Quest APK through Lepton (both listed by Valve; unverified for XR).

### Suggested order

1. Spike: Frame native runtime extensions, and Quest loader init from a
   NativeActivity (no production code).
2. Shared GL/GLES output and binding, tested on Linux desktop (Frame) first,
   since it needs no device packaging.
3. Android XR backend, startup decoupling, manifest variant, loader bundling.
4. Linux XR backend, then the Flatpak manifest and an ARM64 build.
5. Depends Makefile for the OpenXR loader (needed by 3 and 4).

## Phase 7 spike S2: framebuffer 0 restore sites (GL/GLES)

Read-only survey of `xbmc/` for `glBindFramebuffer`, `glDrawBuffer`,
`glReadBuffer`. Question: which code re-binds framebuffer 0 as "the screen",
and which can run while an XR swapchain FBO is the render target.

Sites that bind `0` unconditionally (would drop the XR target):

| File | Lines | When it runs |
|---|---|---|
| `cores/VideoPlayer/VideoRenderers/FrameBufferObject.cpp` | 99, 125 (`Init`, `AttachDepthBuffer`), 158 (`EndRender`) | `EndRender` ends the multipass video draw in `LinuxRendererGL.cpp:1537` and `LinuxRendererGLES.cpp:1508`. Reachable during video. Init runs on renderer (re)configure, which can be mid-frame |
| `cores/RetroPlayer/shaders/gl/ShaderTextureGL.cpp` | `UnbindFBO` | Shader presets (`ShaderPresetGL.cpp:213`). Reachable only while a game plays |
| `cores/RetroPlayer/shaders/gles/ShaderTextureGLES.cpp` | `UnbindFBO` (121) | Same, GLES |

Sites that already save and restore the previous binding (safe as is):
`DRMPRIMECaptureGLES.cpp`, `rendering/capture/CaptureBlit.cpp`,
`RetroPlayer/buffers/RenderBufferFBO.cpp`,
`RetroPlayer/buffers/RenderBufferPoolFBO.cpp`.

Not relevant to XR: iOS/tvOS EAGL views (own default framebuffer), the GBM
GUI composite (`WinSystemGbmGLContext::EndGuiComposite`,
`CGuiCompositeGLES::End`, both through `FrameBufferObject::EndRender`) because
the XR backend does not enable GUI compositing, and tests.

Other default-framebuffer assumptions (not rebinds, but invalid with an FBO):

- `CRenderSystemGL::SetStereoMode` calls `glDrawBuffer(GL_BACK)` on every
  eye pass; `GL_BACK` on an FBO raises `GL_INVALID_OPERATION`. The XR backend
  overrides `SetStereoMode` (D7) and must not call this base version.
- `CScreenshotSurfaceGL::Read` calls `glReadBuffer(GL_BACK)`. GLES has no such
  call. Screenshots in XR are not a goal; the GL one would need the same
  accessor or to be skipped.

Result: 5 call sites in 3 files, all one-line `glBindFramebuffer(.., 0)`.
No window-system code binds 0 (windowing only creates contexts and swaps).
That is small enough for approach (a) of the proposal: a virtual
`CRenderSystemBase::GetDefaultFramebuffer()` returning 0, overridden by the XR
backend to return the current target FBO, called by those 5 sites. The
Retro sites are optional for a first XR version (games are not a target); the
video FBO sites are not. Approach (b) would instead have to know about the
render system's multipass boundaries, so it is not preferred.
No scope change to report.

## Phase 7 spikes S1 and S3: native Linux on the Frame

Probe: `docs/openxr/spike/xr_gl_probe.c` (standalone, dlopen only). Run on
SteamOS 0.4.5 (aarch64, not sandboxed), once from the game-mode dashboard
(gamescope, X11 `:1`, no Wayland) and once from the desktop (nested Plasma,
X11 `:2` and Wayland). The probe needed `XR_API_VERSION_1_0`; the runtime
rejects 1.1.65 (`XR_ERROR_API_VERSION_UNSUPPORTED`). No system loader was
found, so a loader was cross-built and bundled; apps must ship their own.

S1, what the runtime offers:
- SteamVR/OpenXR 2.18.2, `vrclient.so` under `bin/linuxarm64`.
- `XR_KHR_opengl_enable` (GL 4.3 to 4.6), `XR_KHR_opengl_es_enable` (GLES
  1.5 to 3.2), `XR_MNDX_egl_enable`, `XR_KHR_vulkan_enable` and `_enable2`
  (1.0 to 1.2). No `XR_KHR_android_*`, no cylinder layer.
- GL and GLES come from Mesa zink on Turnip (Adreno 750): GL 4.3
  compatibility, GLES 3.2.
- Blend modes: opaque and alpha blend (the Windows-streamed runtime lists
  opaque only). Passthrough background is therefore possible natively.
- Swapchain color formats: only `0x8c41` (SRGB8) and `0x8c43`
  (SRGB8_ALPHA8), plus depth formats. No RGBA8, so layers that need alpha
  must use `0x8c43`. GL writes to an sRGB target are not encoded by default
  but GLES encodes always unless `EXT_sRGB_write_control`; unverified for
  Kodi.
- `XR_KHR_convert_timespec_time` is offered instead of the win32
  performance-counter extension, which `GetDisplayLatency` would need on
  Linux.

S3, session attempts with Kodi-like context attributes (SteamVR):

| Attempt | Dashboard | Desktop |
|---|---|---|
| X11 GLX, legacy compatibility context | pass, VISIBLE | pass, FOCUSED |
| EGL desktop GL via `XR_MNDX_egl_enable` | pass, VISIBLE | pass, FOCUSED |
| EGL GLES 3 via `XR_MNDX_egl_enable` | pass, VISIBLE | pass, FOCUSED |
| Wayland binding (display only) | not run (no Wayland) | session created, never READY |

Passing runs: every swapchain image was a complete FBO attachment, no GL
errors, 180 frames, quad layer visible in the headset.

Findings:
- Session reaches FOCUSED only when launched from the desktop; from the
  dashboard it stayed at VISIBLE. Input is delivered only while FOCUSED
  (plan 4.8), so a dashboard launch may get no controller input. Check in a
  real Kodi run.

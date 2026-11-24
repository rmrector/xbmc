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

Here is the log output for running on the Steam Frame with SteamOS 0.4.5. 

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

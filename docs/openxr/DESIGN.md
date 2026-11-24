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
Costs: no partial redraws while in XR (Phase 7 power work).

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

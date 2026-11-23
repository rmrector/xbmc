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
| D8 | XR input works around the pointer-hiding behaviour; no core change to `CMouseStat`/`CJoystickMonitor` | Keeps the first input PR out of core input code. Revisit only if the workaround proves insufficient. |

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

Known follow-ups (not in this change): the camera parallax offset in
`CGraphicContext::UpdateCameraPosition` applies to any non-OFF/MONO mode;
decide in Phase 3 whether the XR GUI quad wants it. DX11 `BeginRender`
has stereo-mode branching that the XR backend will bypass.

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

## 2. Open decisions (need maintainer/user input)

- Selection mechanism for the XR backend (CLI flag vs setting vs both).
- Backbuffer indirection approach for DX renderers (see FINDINGS 2.4).
- Alpha handling: premultiplied vs unpremultiplied flag (decide after Phase 3 test).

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

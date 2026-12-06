/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "cores/VideoPlayer/VideoRenderers/DebugInfo.h"
#include "windowing/openxr/core/XrLifecycle.h"
#include "windowing/openxr/output/XrIdleFrameGate.h"
#include "windowing/openxr/output/XrOutput.h"
#include "windowing/openxr/overlays/XrOverlayManager.h"
#include "windowing/openxr/overlays/actions/XrActionPanelOverlay.h"
#include "windowing/openxr/overlays/controls/XrControlsPanelOverlay.h"
#include "windowing/openxr/timing/XrFrameClock.h"
#include "windowing/openxr/timing/XrRateMeter.h"
#include "windowing/openxr/timing/XrRefreshRate.h"

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class CVideoReferenceClock;
class CVideoSync;

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief What every OpenXR window system does around its CXrOutput, whatever the graphics API.
 *
 * Owned by the window system as a member, because that already derives from a platform class.
 * It keeps the session alive while the render thread is busy, feeds the video clock, applies the
 * placement settings, pauses and resumes playback, paces recovery and exposes the gamepad.
 */
class CXrBackendCore
{
public:
  CXrBackendCore();
  ~CXrBackendCore();

  //! Connects the frame timer and the virtual gamepad to the output.
  void Attach(CXrOutput& output);

  //! True while a headset session is expected to work; false means the desktop window is used.
  void SetAvailable(bool available) { m_available = available; }
  bool IsAvailable() const { return m_available; }

  //! Waits briefly for the runtime to start the session.
  void WaitForSessionRunning(CXrOutput& output);
  //! Keeps the session alive while the render thread is busy elsewhere, e.g. loading the skin.
  void StartKeepAlive(CXrOutput& output);
  void StopKeepAlive();

  //! A frame starts rendering.
  void OnFrameBegin();
  /*!
   * \brief A frame is presented; the lock keeps the keep-alive thread off the output until released.
   * \param drawn True when the frame was drawn into the images of the headset, false when the
   *              last images are shown again.
   */
  std::unique_lock<std::mutex> OnPresent(bool drawn);

  /*!
   * \brief True when nothing the layers show has changed, so the frame is presented again
   *        without drawing it. Render thread only.
   */
  bool CanPresentUnchanged(const CXrOutput& output);
  //! True while the layers keep their images from one frame to the next.
  bool KeepsLastFrame(const CXrOutput& output) const;

  //! Adds the virtual gamepad while a session runs and removes it afterwards.
  void SetGamepadActive(bool active);
  //! Applies the VR placement settings.
  void UpdatePlacement(CXrOutput& output);
  //! Pauses video while the headset is not worn and resumes it afterwards.
  void UpdateAutoPause(const CXrOutput& output);
  //! Matches the headset's display rate to the video shown full screen, as the setting allows.
  void UpdateRefreshRate(CXrOutput& output);
  //! Closes SteamVR's dashboard a few times once the session is visible. Also called by the
  //! keep-alive thread, because the render thread can be busy for seconds at startup.
  void UpdateDashboard(const CXrOutput& output);
  /*!
   * \brief Runs \p recover when the recovery policy says an attempt is due.
   * \return True when it ran and succeeded.
   */
  bool TryRecover(const std::function<bool()>& recover);

  std::unique_ptr<CVideoSync> CreateVideoSync(CVideoReferenceClock* clock);
  //! Milliseconds, negative when unknown.
  float GetLatencyMs() const { return m_frameTimer->GetLatencyMs(); }
  //! Hz, 0 until the first frame.
  float GetRefreshRate() const { return m_frameTimer->GetFps(); }

  XrDebugStats GetDebugStats(const CXrOutput& output);
  std::vector<std::string> GetPlayerDebugInfo(const CXrOutput& output);

  /*!
   * \brief Redraws the overlays that are due. Call while holding the lock OnPresent() returned.
   * \param begin Binds the target of an overlay's layer, as the window system does for its own.
   */
  void RenderOverlays(const CXrOutput& output, const XrBeginOverlay& begin);
  //! Adds the GPU time of finished frames, in milliseconds. Call while holding the lock OnPresent()
  //! returned.
  void AddGpuTimes(const std::vector<float>& frameMs);
  //! True when an overlay is drawn on the layer.
  bool HasOverlay(XrLayerKind kind) const { return m_overlays.HasOverlay(kind); }
  //! True while the overlay on the layer has an image to show.
  bool IsOverlayActive(XrLayerKind kind) const { return m_overlays.IsActive(kind); }

private:
  void KeepAliveLoop(CXrOutput& output);
  XrDebugStats CollectDebugStats(const CXrOutput& output) const;

  std::shared_ptr<CXrFrameTimer> m_frameTimer{std::make_shared<CXrFrameTimer>()};
  CXrAutoPause m_autoPause;
  //! The render thread and the keep-alive thread both close the dashboard.
  std::mutex m_dashboardMutex;
  CXrDashboardCloser m_dashboard;
  CXrRecoveryPolicy m_recovery;
  //! Render thread only.
  CXrRefreshRatePolicy m_refreshRate;
  //! Render thread only.
  CXrIdleFrameGate m_idleGate;
  //! Guards the output, m_frameInProgress and m_lastPresent against the keep-alive thread.
  std::mutex m_mutex;
  bool m_frameInProgress{false};
  std::chrono::steady_clock::time_point m_lastPresent{std::chrono::steady_clock::now()};
  std::chrono::steady_clock::time_point m_frameBegin{std::chrono::steady_clock::now()};
  //! Frames Kodi rendered and how long each took; guarded by m_mutex.
  CXrRateMeter m_render;
  //! Frames whose GPU time was measured and how long the GPU took; guarded by m_mutex.
  CXrRateMeter m_gpu;
  CXrOverlayManager m_overlays;
  //! Owned by m_overlays.
  CXrActionPanelOverlay* m_actionPanel{nullptr};
  CXrControlsPanelOverlay* m_controlsPanel{nullptr};
  //! Render thread only.
  XrPlacement m_placement;
  std::thread m_keepAlive;
  std::atomic<bool> m_stopKeepAlive{false};
  //! Read by the video reference clock thread.
  std::atomic<bool> m_available{false};
  bool m_gamepadActive{false};
};

} // namespace KODI::WINDOWING::OPENXR

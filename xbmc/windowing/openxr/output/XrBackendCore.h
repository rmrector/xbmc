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
#include "windowing/openxr/output/XrOutput.h"
#include "windowing/openxr/timing/XrFrameClock.h"
#include "windowing/openxr/timing/XrRateMeter.h"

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
  ~CXrBackendCore() { StopKeepAlive(); }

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
  //! A frame is presented; the lock keeps the keep-alive thread off the output until released.
  std::unique_lock<std::mutex> OnPresent();

  //! Adds the virtual gamepad while a session runs and removes it afterwards.
  void SetGamepadActive(bool active);
  //! Applies the VR placement settings.
  void UpdatePlacement(CXrOutput& output);
  //! Pauses video while the headset is not worn and resumes it afterwards.
  void UpdateAutoPause(const CXrOutput& output);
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
  DEBUG_INFO_RENDER GetDebugInfo(const CXrOutput& output);

  //! True when the statistics panel is due for a redraw; it changes a few times a second at most.
  bool IsStatsPanelDue();
  //! Text of the statistics panel. Call while holding the lock OnPresent() returned.
  std::vector<std::string> GetStatsPanelLines(const CXrOutput& output);
  //! Draws a thin frame around the text strip of an image of the given size.
  static void DrawStatsBorder(int width, int height);

private:
  void KeepAliveLoop(CXrOutput& output);
  XrDebugStats CollectDebugStats(const CXrOutput& output) const;

  std::shared_ptr<CXrFrameTimer> m_frameTimer{std::make_shared<CXrFrameTimer>()};
  CXrAutoPause m_autoPause;
  CXrRecoveryPolicy m_recovery;
  //! Guards the output, m_frameInProgress and m_lastPresent against the keep-alive thread.
  std::mutex m_mutex;
  bool m_frameInProgress{false};
  std::chrono::steady_clock::time_point m_lastPresent{std::chrono::steady_clock::now()};
  std::chrono::steady_clock::time_point m_frameBegin{std::chrono::steady_clock::now()};
  //! Frames Kodi rendered and how long each took; guarded by m_mutex.
  CXrRateMeter m_render;
  std::chrono::steady_clock::time_point m_lastStatsPanel{};
  std::thread m_keepAlive;
  std::atomic<bool> m_stopKeepAlive{false};
  //! Read by the video reference clock thread.
  std::atomic<bool> m_available{false};
  bool m_gamepadActive{false};
};

} // namespace KODI::WINDOWING::OPENXR

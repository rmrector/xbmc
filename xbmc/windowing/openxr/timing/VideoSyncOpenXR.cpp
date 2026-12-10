/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/timing/VideoSyncOpenXR.h"

#include "cores/VideoPlayer/VideoReferenceClock.h"
#include "utils/log.h"

#include <chrono>
#include <cmath>

namespace KODI::WINDOWING::OPENXR
{

namespace
{
// Refresh rates closer than this are the same rate.
constexpr float FPS_TOLERANCE = 0.5f;
// Frames stop while the session is not running; stay responsive to the stop event.
constexpr auto EVENT_WAIT = std::chrono::milliseconds(250);
} // namespace

CVideoSyncOpenXR::CVideoSyncOpenXR(CVideoReferenceClock* clock,
                                   std::shared_ptr<CXrFrameTimer> timer)
  : CVideoSync(clock), m_timer(std::move(timer))
{
}

bool CVideoSyncOpenXR::Setup()
{
  CLog::LogF(LOGDEBUG, "setting up");
  GetFps();
  return true;
}

void CVideoSyncOpenXR::Run(CEvent& stopEvent)
{
  XbmcThreads::CEventGroup group{&stopEvent, &m_timer->GetEvent()};

  while (true)
  {
    // Waiting consumes the auto-reset stop event, so Signaled() cannot be asked afterwards.
    if (group.wait(EVENT_WAIT) == &stopEvent)
      return;

    int vblanks = 0;
    int64_t hostTime = 0;
    if (m_timer->Take(vblanks, hostTime))
      m_refClock->UpdateClock(vblanks, static_cast<uint64_t>(hostTime));

    // The clock is set up again with the new rate.
    const float fps = m_timer->GetFps();
    if (fps > 0.0f && std::fabs(fps - m_fps) > FPS_TOLERANCE)
      return;
  }
}

void CVideoSyncOpenXR::Cleanup()
{
  CLog::LogF(LOGDEBUG, "cleaning up");
}

float CVideoSyncOpenXR::GetFps()
{
  m_fps = m_timer->GetFps();
  if (m_fps <= 0.0f)
    m_fps = 60.0f;

  CLog::LogF(LOGDEBUG, "refresh rate {:.3f} Hz", m_fps);
  return m_fps;
}

} // namespace KODI::WINDOWING::OPENXR

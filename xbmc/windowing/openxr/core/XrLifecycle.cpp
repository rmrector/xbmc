/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/core/XrLifecycle.h"

#include <algorithm>

namespace KODI::WINDOWING::OPENXR
{

XrPauseAction CXrAutoPause::Update(bool visible, bool playing, bool paused)
{
  XrPauseAction action = XrPauseAction::NONE;

  if (!visible && m_wasVisible && playing)
  {
    m_pausedByUs = true;
    action = XrPauseAction::PAUSE;
  }
  else if (visible && !m_wasVisible)
  {
    if (m_pausedByUs && paused)
      action = XrPauseAction::RESUME;
    m_pausedByUs = false;
  }

  m_wasVisible = visible;
  return action;
}

bool CXrDashboardCloser::Update(bool visible, Clock::time_point now)
{
  if (!visible || m_closes >= MAX_CLOSES)
    return false;
  if (m_closes > 0 && now - m_lastClose < INTERVAL)
    return false;

  ++m_closes;
  m_lastClose = now;
  return true;
}

bool CXrRecoveryPolicy::ShouldAttempt(Clock::time_point now) const
{
  if (GaveUp())
    return false;
  if (!m_hasAttempt || m_failures == 0)
    return true;

  const auto delay = std::min(FIRST_DELAY * (1 << std::min(m_failures - 1, 4)), MAX_DELAY);
  return now - m_lastAttempt >= delay;
}

void CXrRecoveryPolicy::OnAttempt(Clock::time_point now, bool success)
{
  m_hasAttempt = true;
  m_lastAttempt = now;
  m_failures = success ? 0 : m_failures + 1;
}

} // namespace KODI::WINDOWING::OPENXR

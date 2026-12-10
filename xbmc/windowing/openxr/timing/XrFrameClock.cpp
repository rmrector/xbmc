/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/timing/XrFrameClock.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace KODI::WINDOWING::OPENXR
{

int CXrFrameClock::OnFrame(XrTime displayTime, XrDuration period)
{
  if (period > 0)
    m_period = period;

  int vblanks = 0;
  if (m_hasLast && m_period > 0 && displayTime > m_lastTime)
  {
    const double periods =
        static_cast<double>(displayTime - m_lastTime) / static_cast<double>(m_period);
    vblanks = std::min(static_cast<int>(std::lround(periods)), MAX_VBLANKS);
  }

  if (!m_hasLast || displayTime > m_lastTime)
    m_lastTime = displayTime;
  m_hasLast = true;
  return vblanks;
}

float CXrFrameClock::GetFps() const
{
  if (m_period <= 0)
    return 0.0f;
  return static_cast<float>(1.0e9 / static_cast<double>(m_period));
}

void CXrFrameTimer::Publish(const XrFrameSample& sample)
{
  {
    std::lock_guard lock(m_mutex);
    const int vblanks = m_clock.OnFrame(sample.displayTime, sample.period);
    m_vblanks += vblanks;
    m_hostTime = sample.hostTime;

    if (vblanks > 0)
    {
      const auto now = std::chrono::steady_clock::now().time_since_epoch();
      m_meter.Add(std::chrono::duration_cast<std::chrono::nanoseconds>(now).count(),
                  static_cast<float>(vblanks * static_cast<double>(sample.period) / 1.0e6));
      m_missed += vblanks - 1;
    }

    // Smooth jitter; the first value is taken as is.
    constexpr float WEIGHT = 0.1f;
    const auto smooth = [&sample](float& value)
    {
      if (sample.latencyMs < 0.0f)
        value = -1.0f;
      else if (value < 0.0f)
        value = sample.latencyMs;
      else
        value += (sample.latencyMs - value) * WEIGHT;
    };
    smooth(m_latencyMs);
    smooth(m_frameDrawn ? m_drawnLatencyMs : m_idleLatencyMs);
  }
  m_event.Set();
}

bool CXrFrameTimer::Take(int& vblanks, int64_t& hostTime)
{
  std::lock_guard lock(m_mutex);
  if (m_vblanks <= 0)
    return false;

  vblanks = m_vblanks;
  hostTime = m_hostTime;
  m_vblanks = 0;
  return true;
}

float CXrFrameTimer::GetFps() const
{
  std::lock_guard lock(m_mutex);
  return m_clock.GetFps();
}

float CXrFrameTimer::GetLatencyMs() const
{
  std::lock_guard lock(m_mutex);
  return m_latencyMs;
}

void CXrFrameTimer::SetFrameDrawn(bool drawn)
{
  std::lock_guard lock(m_mutex);
  m_frameDrawn = drawn;
}

float CXrFrameTimer::GetDrawnLatencyMs() const
{
  std::lock_guard lock(m_mutex);
  return m_drawnLatencyMs;
}

float CXrFrameTimer::GetIdleLatencyMs() const
{
  std::lock_guard lock(m_mutex);
  return m_idleLatencyMs;
}

XrRateStats CXrFrameTimer::GetFrameStats() const
{
  const auto now = std::chrono::steady_clock::now().time_since_epoch();
  std::lock_guard lock(m_mutex);
  return m_meter.Get(std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
}

int64_t CXrFrameTimer::GetMissedFrames() const
{
  std::lock_guard lock(m_mutex);
  return m_missed;
}

} // namespace KODI::WINDOWING::OPENXR

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/timing/XrRateMeter.h"

#include <algorithm>

namespace KODI::WINDOWING::OPENXR
{

void CXrRateMeter::Add(int64_t nowNs, float valueMs)
{
  if (!m_started || nowNs - m_lastEvent >= 2 * WINDOW_NS)
  {
    m_started = true;
    m_windowStart = nowNs;
    m_count = 0;
    m_sumMs = 0.0;
    m_maxMs = 0.0f;
  }
  m_lastEvent = nowNs;

  ++m_count;
  m_sumMs += static_cast<double>(valueMs);
  m_maxMs = std::max(m_maxMs, valueMs);

  const int64_t elapsed = nowNs - m_windowStart;
  if (elapsed < WINDOW_NS)
    return;

  m_published.rate = static_cast<float>(static_cast<double>(m_count) * 1.0e9 /
                                        static_cast<double>(elapsed));
  m_published.averageMs = static_cast<float>(m_sumMs / m_count);
  m_published.maxMs = m_maxMs;

  m_windowStart = nowNs;
  m_count = 0;
  m_sumMs = 0.0;
  m_maxMs = 0.0f;
}

XrRateStats CXrRateMeter::Get(int64_t nowNs) const
{
  if (!m_started || nowNs - m_lastEvent >= 2 * WINDOW_NS)
    return {};
  return m_published;
}

} // namespace KODI::WINDOWING::OPENXR

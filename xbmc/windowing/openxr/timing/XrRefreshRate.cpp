/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/timing/XrRefreshRate.h"

#include <cmath>

namespace KODI::WINDOWING::OPENXR
{

namespace
{
constexpr float TOLERANCE = 0.005f;

bool IsWholeMultiple(float rate, float contentFps)
{
  const float ratio = rate / contentFps;
  const float multiple = std::round(ratio);
  return multiple >= 1.0f && std::fabs(ratio - multiple) <= TOLERANCE * multiple;
}
} // namespace

float ChooseDisplayRefreshRate(float contentFps, const std::vector<float>& supported)
{
  if (contentFps <= 0.0f)
    return 0.0f;

  float best = 0.0f;
  for (const float rate : supported)
  {
    if (rate > 0.0f && IsWholeMultiple(rate, contentFps) && (best == 0.0f || rate < best))
      best = rate;
  }
  return best;
}

std::optional<float> CXrRefreshRatePolicy::Update(float contentFps,
                                                  bool restoreWhenIdle,
                                                  const std::vector<float>& supported)
{
  float wanted = m_requested;
  if (contentFps > 0.0f)
    wanted = ChooseDisplayRefreshRate(contentFps, supported);
  else if (restoreWhenIdle)
    wanted = 0.0f;

  if (wanted == m_requested)
    return std::nullopt;

  m_requested = wanted;
  return wanted;
}

} // namespace KODI::WINDOWING::OPENXR

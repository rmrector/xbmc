/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/timing/XrRefreshRate.h"

#include <algorithm>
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

// Seconds a picture is off its time when held for whole refreshes.
float CadenceError(float rate, float contentFps)
{
  const float refreshes = std::max(1.0f, std::round(rate / contentFps));
  return std::fabs(1.0f / contentFps - refreshes / rate);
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
  if (best > 0.0f)
    return best;

  // No whole multiple: the rate whose uneven cadence is shortest, the lowest on a tie.
  constexpr float TIE = 1e-5f;
  float bestError = 0.0f;
  for (const float rate : supported)
  {
    if (rate <= 0.0f)
      continue;
    const float error = CadenceError(rate, contentFps);
    if (best == 0.0f || error < bestError - TIE || (error <= bestError + TIE && rate < best))
    {
      best = rate;
      bestError = error;
    }
  }
  return best;
}

float NearestSupportedRate(float wanted, const std::vector<float>& supported)
{
  float best = 0.0f;
  for (const float rate : supported)
  {
    if (rate <= 0.0f)
      continue;
    const float distance = std::fabs(rate - wanted);
    const float bestDistance = std::fabs(best - wanted);
    if (best == 0.0f || distance < bestDistance || (distance == bestDistance && rate < best))
      best = rate;
  }
  return best > 0.0f ? best : wanted;
}

std::optional<float> CXrRefreshRatePolicy::Update(float contentFps,
                                                  bool restoreWhenIdle,
                                                  const std::vector<float>& supported,
                                                  float idleRate)
{
  float wanted = m_requested;
  if (contentFps > 0.0f)
  {
    wanted = ChooseDisplayRefreshRate(contentFps, supported);
    if (wanted == 0.0f)
      wanted = idleRate;
  }
  else if (restoreWhenIdle || m_requested == 0.0f)
    wanted = idleRate;

  if (wanted == m_requested)
    return std::nullopt;

  m_requested = wanted;
  return wanted;
}

} // namespace KODI::WINDOWING::OPENXR

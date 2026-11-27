/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrDisparity.h"

#include <algorithm>
#include <cmath>

namespace KODI::WINDOWING::OPENXR
{

float ComputeHalfIpd(const std::array<XrView, 2>& views)
{
  const XrVector3f& a = views[0].pose.position;
  const XrVector3f& b = views[1].pose.position;
  const float dx = a.x - b.x;
  const float dy = a.y - b.y;
  const float dz = a.z - b.z;
  return 0.5f * std::sqrt(dx * dx + dy * dy + dz * dz);
}

float ComputeGuiShiftPixels(float depth, const DisparityParams& params)
{
  if (params.guiWidth <= 0 || params.quadWidth <= 0.0f)
    return 0.0f;

  const float factor = std::min(depth * params.comfort, MAX_DEPTH_FACTOR);
  const float shiftMeters = params.halfIpd * (1.0f / (1.0f - factor) - 1.0f);
  return shiftMeters / (params.quadWidth / static_cast<float>(params.guiWidth));
}

} // namespace KODI::WINDOWING::OPENXR

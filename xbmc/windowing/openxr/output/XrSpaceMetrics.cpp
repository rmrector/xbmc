/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrSpaceMetrics.h"

#include <cmath>
#include <numbers>

namespace KODI::WINDOWING::OPENXR
{

namespace
{
constexpr float RAD_TO_DEG = 180.0f / std::numbers::pi_v<float>;
constexpr float DEG_TO_RAD = std::numbers::pi_v<float> / 180.0f;
} // namespace

XrTracking ClassifyTracking(XrSpaceLocationFlags flags,
                            XrSpaceLocationFlags validBit,
                            XrSpaceLocationFlags trackedBit)
{
  if (flags & trackedBit)
    return XrTracking::TRACKED;
  if (flags & validBit)
    return XrTracking::ESTIMATED;
  return XrTracking::NONE;
}

XrStageInfo ClassifyStageBounds(XrResult result, const XrExtent2Df& extent)
{
  if (result == XR_SPACE_BOUNDS_UNAVAILABLE)
    return {XrStageBounds::UNAVAILABLE, {}};
  if (XR_FAILED(result))
    return {};
  return {XrStageBounds::AVAILABLE, extent};
}

float ComputeYawDegrees(const XrQuaternionf& q)
{
  const float forwardX = 2.0f * (q.w * q.y + q.x * q.z);
  const float forwardZ = 1.0f - 2.0f * (q.x * q.x + q.y * q.y);
  return std::atan2(forwardX, forwardZ) * RAD_TO_DEG;
}

float ComputeScreenAngleDegrees(float width, float distance)
{
  if (width <= 0.0f || distance <= 0.0f)
    return 0.0f;
  return 2.0f * std::atan(width / (2.0f * distance)) * RAD_TO_DEG;
}

float ComputeQuadPixelsPerDegree(int pixels, float width, float distance)
{
  if (pixels <= 0 || width <= 0.0f || distance <= 0.0f)
    return 0.0f;
  return static_cast<float>(pixels) * distance * DEG_TO_RAD / width;
}

float ComputeViewPixelsPerDegree(int pixels, const XrFovf& fov)
{
  const float span = std::tan(fov.angleRight) - std::tan(fov.angleLeft);
  if (pixels <= 0 || span <= 0.0f)
    return 0.0f;
  return static_cast<float>(pixels) / span * DEG_TO_RAD;
}

} // namespace KODI::WINDOWING::OPENXR

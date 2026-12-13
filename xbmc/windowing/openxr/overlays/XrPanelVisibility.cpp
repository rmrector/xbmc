/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/XrPanelVisibility.h"

#include <algorithm>
#include <cmath>

namespace KODI::WINDOWING::OPENXR
{

namespace
{
constexpr float DEGREES = 0.01745329252f;
// Gaze angles (panel direction from the view's center) between which the allowed turn narrows.
constexpr float CENTER_GAZE = 15.0f * DEGREES;
constexpr float EDGE_GAZE = 60.0f * DEGREES;
// The panel is gone from here to here, to keep it out of the periphery and from behind.
constexpr float GONE_GAZE_START = 70.0f * DEGREES;
constexpr float GONE_GAZE_END = 90.0f * DEGREES;
// Largest angle between the panel's normal and the line to the viewer that still shows it.
constexpr float TURN_AT_CENTER = 75.0f * DEGREES;
constexpr float TURN_AT_EDGE = 35.0f * DEGREES;
constexpr float FADE_WIDTH = 15.0f * DEGREES;

float SmoothStep(float edge0, float edge1, float x)
{
  const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

XrVector3f Rotate(const XrQuaternionf& q, const XrVector3f& v)
{
  const XrVector3f cross{q.y * v.z - q.z * v.y, q.z * v.x - q.x * v.z, q.x * v.y - q.y * v.x};
  const XrVector3f cross2{q.y * cross.z - q.z * cross.y, q.z * cross.x - q.x * cross.z,
                          q.x * cross.y - q.y * cross.x};
  return {v.x + 2.0f * (q.w * cross.x + cross2.x), v.y + 2.0f * (q.w * cross.y + cross2.y),
          v.z + 2.0f * (q.w * cross.z + cross2.z)};
}
} // namespace

XrPosef ComposePoses(const XrPosef& parent, const XrPosef& local)
{
  const XrQuaternionf& a = parent.orientation;
  const XrQuaternionf& b = local.orientation;
  XrPosef result;
  result.orientation = {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
                        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
                        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
                        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
  const XrVector3f offset = Rotate(parent.orientation, local.position);
  result.position = {parent.position.x + offset.x, parent.position.y + offset.y,
                     parent.position.z + offset.z};
  return result;
}

float ComputePanelOpacity(const XrPosef& panelInHead, float turnScale)
{
  const XrVector3f& p = panelInHead.position;
  const float distance = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
  if (distance < 1e-4f)
    return 0.0f;

  const float gaze = std::acos(std::clamp(-p.z / distance, -1.0f, 1.0f));
  const float centrality = 1.0f - SmoothStep(CENTER_GAZE, EDGE_GAZE, gaze);
  const float allowedTurn =
      (TURN_AT_EDGE + (TURN_AT_CENTER - TURN_AT_EDGE) * centrality) * turnScale;

  const XrVector3f normal = Rotate(panelInHead.orientation, {0.0f, 0.0f, 1.0f});
  const float facing = std::clamp(-(normal.x * p.x + normal.y * p.y + normal.z * p.z) / distance,
                                  -1.0f, 1.0f);
  const float turn = std::acos(facing);

  return (1.0f - SmoothStep(allowedTurn - FADE_WIDTH, allowedTurn, turn)) *
         (1.0f - SmoothStep(GONE_GAZE_START, GONE_GAZE_END, gaze));
}

} // namespace KODI::WINDOWING::OPENXR

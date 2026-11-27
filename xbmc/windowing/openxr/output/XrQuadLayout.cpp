/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrQuadLayout.h"

#include <cmath>

namespace KODI::WINDOWING::OPENXR
{

GuiQuad ComputeGuiQuad(float distance, float width, int guiWidth, int guiHeight)
{
  GuiQuad quad{};
  quad.pose.orientation.w = 1.0f;
  quad.pose.position.z = -distance;
  quad.size.width = width;
  quad.size.height = guiWidth > 0 ? width * static_cast<float>(guiHeight) / guiWidth : 0.0f;
  return quad;
}

GuiQuad ComputeLayerQuad(XrLayerKind kind,
                         float distance,
                         float width,
                         const LayerOffsets& offsets,
                         int guiWidth,
                         int guiHeight)
{
  float offset = 0.0f;
  switch (kind)
  {
    case XrLayerKind::VIDEO:
      break;
    case XrLayerKind::SUBTITLES:
      offset = offsets.subtitles;
      break;
    case XrLayerKind::GUI:
      offset = offsets.gui;
      break;
    case XrLayerKind::STATS_PANEL:
      break;
  }
  return ComputeGuiQuad(distance - offset, width, guiWidth, guiHeight);
}

GuiQuad ComputeFloorQuad(float screenDistance,
                         float towardOrigin,
                         float width,
                         float tiltDegrees,
                         float floorHeight,
                         int guiWidth,
                         int guiHeight)
{
  constexpr float PI = 3.14159265358979f;
  GuiQuad quad = ComputeGuiQuad(screenDistance, width, guiWidth, guiHeight);

  // A quad faces +z; turning it by -90 degrees about x lays it flat with its top edge away
  // from the viewer.
  const float tilt = tiltDegrees * PI / 180.0f;
  const float pitch = tilt - PI / 2.0f;
  quad.pose.orientation = {std::sin(pitch / 2.0f), 0.0f, 0.0f, std::cos(pitch / 2.0f)};

  const float halfHeight = quad.size.height / 2.0f;
  quad.pose.position.x = 0.0f;
  quad.pose.position.y = floorHeight + halfHeight * std::sin(tilt);
  quad.pose.position.z = -(screenDistance - towardOrigin) - halfHeight * std::cos(tilt);
  return quad;
}

XrRect2Di ComputeStatsImageRect(int width, int height, bool originBottomLeft)
{
  // Five lines of the debug font and its margin, as a share of the image height.
  constexpr float TEXT_HEIGHT_SHARE = 0.3f;
  const int stripHeight = static_cast<int>(static_cast<float>(height) * TEXT_HEIGHT_SHARE);
  return {{0, originBottomLeft ? height - stripHeight : 0}, {width, stripHeight}};
}

EyeQuads ChooseEyeQuads(bool perEye, const std::array<bool, 2>& hasImage)
{
  EyeQuads result;
  if (perEye)
  {
    if (hasImage[0] && hasImage[1])
    {
      result.quads = {{{0, XR_EYE_VISIBILITY_LEFT}, {1, XR_EYE_VISIBILITY_RIGHT}}};
      result.count = 2;
    }
  }
  else if (hasImage[0])
  {
    result.quads[0] = {0, XR_EYE_VISIBILITY_BOTH};
    result.count = 1;
  }
  return result;
}

} // namespace KODI::WINDOWING::OPENXR

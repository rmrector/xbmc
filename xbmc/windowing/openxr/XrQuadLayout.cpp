/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "XrQuadLayout.h"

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
    case XrLayerKind::DEBUG_PANEL:
      offset = offsets.gui;
      break;
  }
  return ComputeGuiQuad(distance - offset, width, guiWidth, guiHeight);
}

GuiQuad ComputeDebugQuad(float distance,
                         float screenWidth,
                         float scale,
                         float gap,
                         float vertical,
                         int guiWidth,
                         int guiHeight)
{
  GuiQuad quad = ComputeGuiQuad(distance, screenWidth * scale, guiWidth, guiHeight);
  const float screenHeight =
      guiWidth > 0 ? screenWidth * static_cast<float>(guiHeight) / guiWidth : 0.0f;

  quad.pose.position.y = (screenHeight - quad.size.height) / 2.0f * (1.0f - 2.0f * vertical);

  // Turn about the left edge, which stays next to the screen, so the quad does not swing behind it.
  const float leftEdgeX = screenWidth / 2.0f + gap;
  const float yaw = -std::atan2(leftEdgeX + quad.size.width / 2.0f, distance);
  quad.pose.orientation = {0.0f, std::sin(yaw / 2.0f), 0.0f, std::cos(yaw / 2.0f)};

  const float halfWidth = quad.size.width / 2.0f;
  quad.pose.position.x = leftEdgeX + halfWidth * std::cos(yaw);
  quad.pose.position.z = -distance - halfWidth * std::sin(yaw);
  return quad;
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

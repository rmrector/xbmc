/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrQuadLayout.h"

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
    case XrLayerKind::BACKGROUND:
    case XrLayerKind::VIDEO:
      break;
    case XrLayerKind::SUBTITLES:
      offset = offsets.subtitles;
      break;
    case XrLayerKind::GUI:
      offset = offsets.gui;
      break;
    case XrLayerKind::STATS_PANEL:
    case XrLayerKind::ACTION_PANEL:
    case XrLayerKind::CONTROLS_PANEL:
      break;
  }
  return ComputeGuiQuad(distance - offset, width, guiWidth, guiHeight);
}

XrRect2Di ComputeOverlayImageRect(const XrExtent2Di& size, int imageHeight, bool originBottomLeft)
{
  return {{0, originBottomLeft ? imageHeight - size.height : 0}, size};
}

EyeQuads ChooseEyeQuads(bool perEye, const std::array<bool, 2>& hasImage, bool splitShared)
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
    if (splitShared)
    {
      result.quads = {{{0, XR_EYE_VISIBILITY_LEFT}, {0, XR_EYE_VISIBILITY_RIGHT}}};
      result.count = 2;
    }
    else
    {
      result.quads[0] = {0, XR_EYE_VISIBILITY_BOTH};
      result.count = 1;
    }
  }
  return result;
}

} // namespace KODI::WINDOWING::OPENXR

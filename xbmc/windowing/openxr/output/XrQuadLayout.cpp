/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrQuadLayout.h"

#include <algorithm>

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

namespace
{
float LayerOffset(XrLayerKind kind, const LayerOffsets& offsets)
{
  switch (kind)
  {
    case XrLayerKind::SUBTITLES:
      return offsets.subtitles;
    case XrLayerKind::GUI:
      return offsets.gui;
    default:
      return 0.0f;
  }
}

constexpr float MIN_CURVATURE = 0.01f;
constexpr float MIN_RADIUS = 0.1f;
constexpr float MAX_CENTRAL_ANGLE = 6.0f; // below 2 pi
} // namespace

GuiQuad ComputeLayerQuad(XrLayerKind kind,
                         float distance,
                         float width,
                         const LayerOffsets& offsets,
                         int guiWidth,
                         int guiHeight)
{
  return ComputeGuiQuad(distance - LayerOffset(kind, offsets), width, guiWidth, guiHeight);
}

std::optional<GuiCylinder> ComputeLayerCylinder(XrLayerKind kind,
                                                float distance,
                                                float width,
                                                const LayerOffsets& offsets,
                                                int guiWidth,
                                                int guiHeight,
                                                float curvature)
{
  if (curvature < MIN_CURVATURE || guiWidth <= 0 || guiHeight <= 0 || width <= 0.0f)
    return std::nullopt;

  // All layers share the center of the video's cylinder, so a nearer layer has a smaller radius.
  const float videoRadius = distance / std::min(curvature, 1.0f);
  const float radius = videoRadius - LayerOffset(kind, offsets);
  if (radius < MIN_RADIUS)
    return std::nullopt;

  GuiCylinder cylinder{};
  cylinder.pose.orientation.w = 1.0f;
  cylinder.pose.position.z = videoRadius - distance;
  cylinder.radius = radius;
  cylinder.centralAngle = std::min(width / radius, MAX_CENTRAL_ANGLE);
  cylinder.aspectRatio = static_cast<float>(guiWidth) / static_cast<float>(guiHeight);
  return cylinder;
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

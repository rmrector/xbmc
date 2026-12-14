/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrQuadLayout.h"

#include <algorithm>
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

XrPosef PitchAboutOrigin(const XrPosef& pose, float degrees)
{
  const float half = degrees * 0.5f * 3.14159265358979f / 180.0f;
  const float s = std::sin(half);
  const float c = std::cos(half);
  // Rotation about +x by the angle, applied to the position and, in front, to the orientation.
  const float sin2 = 2.0f * s * c;
  const float cos2 = c * c - s * s;

  XrPosef out = pose;
  out.position.y = pose.position.y * cos2 - pose.position.z * sin2;
  out.position.z = pose.position.y * sin2 + pose.position.z * cos2;
  const XrQuaternionf& q = pose.orientation;
  out.orientation.x = c * q.x + s * q.w;
  out.orientation.y = c * q.y - s * q.z;
  out.orientation.z = c * q.z + s * q.y;
  out.orientation.w = c * q.w - s * q.x;
  return out;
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

std::optional<VideoCrop> ComputeVideoCrop(const XrRect2Di& rect,
                                          int imageWidth,
                                          int imageHeight,
                                          bool originBottomLeft)
{
  if (imageWidth <= 0 || imageHeight <= 0)
    return std::nullopt;

  const int x1 = std::max(rect.offset.x, 0);
  const int y1 = std::max(rect.offset.y, 0);
  const int x2 = std::min(rect.offset.x + rect.extent.width, imageWidth);
  const int y2 = std::min(rect.offset.y + rect.extent.height, imageHeight);
  if (x2 <= x1 || y2 <= y1)
    return std::nullopt;
  if (x2 - x1 == imageWidth && y2 - y1 == imageHeight)
    return std::nullopt;

  const float width = static_cast<float>(imageWidth);
  const float height = static_cast<float>(imageHeight);

  VideoCrop crop{};
  crop.imageRect = {{x1, originBottomLeft ? imageHeight - y2 : y1}, {x2 - x1, y2 - y1}};
  crop.scaleX = static_cast<float>(x2 - x1) / width;
  crop.scaleY = static_cast<float>(y2 - y1) / height;
  crop.offsetX = (static_cast<float>(x1 + x2) / 2.0f - width / 2.0f) / width;
  crop.offsetY = (height / 2.0f - static_cast<float>(y1 + y2) / 2.0f) / height;
  return crop;
}

GuiQuad ApplyVideoCrop(const GuiQuad& quad, const VideoCrop& crop)
{
  GuiQuad result = quad;
  result.pose.position.x += crop.offsetX * quad.size.width;
  result.pose.position.y += crop.offsetY * quad.size.height;
  result.size.width = quad.size.width * crop.scaleX;
  result.size.height = quad.size.height * crop.scaleY;
  return result;
}

GuiCylinder ApplyVideoCrop(const GuiCylinder& cylinder, const VideoCrop& crop)
{
  // The pose is the axis of the cylinder, so turning it about y moves the arc sideways.
  const float yaw = -crop.offsetX * cylinder.centralAngle;
  const float height = cylinder.radius * cylinder.centralAngle / cylinder.aspectRatio;

  GuiCylinder result = cylinder;
  result.pose.orientation = {0.0f, std::sin(yaw / 2.0f), 0.0f, std::cos(yaw / 2.0f)};
  result.pose.position.y += crop.offsetY * height;
  result.centralAngle = cylinder.centralAngle * crop.scaleX;
  result.aspectRatio = cylinder.aspectRatio * crop.scaleX / crop.scaleY;
  return result;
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

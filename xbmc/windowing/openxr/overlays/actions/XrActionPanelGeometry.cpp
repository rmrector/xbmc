/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/actions/XrActionPanelGeometry.h"

#include <algorithm>
#include <cmath>

namespace KODI::WINDOWING::OPENXR
{

namespace
{
constexpr int PADDING = 32;
constexpr int BUTTON_WIDTH = 680;
constexpr int BUTTON_HEIGHT = 88;
constexpr int BUTTON_SPACING = 12;

// Angle of the panel's normal from -y towards -x, in the grip's x-y plane.
constexpr float TILT_RADIANS = 0.7854f;
// How far the panel's center is from the grip along its normal, and up or down along +z.
constexpr float OFFSET_ALONG_NORMAL = 0.06f;
constexpr float OFFSET_UPDOWN = 0.03f;

XrVector3f Rotate(const XrQuaternionf& q, const XrVector3f& v)
{
  // v' = v + 2w(u x v) + 2u x (u x v), u = (x, y, z)
  const XrVector3f cross{q.y * v.z - q.z * v.y, q.z * v.x - q.x * v.z, q.x * v.y - q.y * v.x};
  const XrVector3f cross2{q.y * cross.z - q.z * cross.y, q.z * cross.x - q.x * cross.z,
                          q.x * cross.y - q.y * cross.x};
  return {v.x + 2.0f * (q.w * cross.x + cross2.x), v.y + 2.0f * (q.w * cross.y + cross2.y),
          v.z + 2.0f * (q.w * cross.z + cross2.z)};
}

float Dot(const XrVector3f& a, const XrVector3f& b)
{
  return a.x * b.x + a.y * b.y + a.z * b.z;
}
} // namespace

XrPanelLayout ComputePanelLayout(size_t buttonCount, float scale)
{
  const auto scaled = [scale](int value)
  { return std::max(1, static_cast<int>(std::lround(static_cast<float>(value) * scale))); };
  const int padding = scaled(PADDING);
  const int buttonWidth = scaled(BUTTON_WIDTH);
  const int buttonHeight = scaled(BUTTON_HEIGHT);
  const int spacing = scaled(BUTTON_SPACING);

  XrPanelLayout layout;
  const int count = static_cast<int>(buttonCount);
  layout.size.width = 2 * padding + buttonWidth;
  layout.size.height =
      2 * padding + (count > 0 ? count * buttonHeight + (count - 1) * spacing : 0);
  for (int i = 0; i < count; ++i)
    layout.buttons.push_back(
        {{padding, padding + i * (buttonHeight + spacing)}, {buttonWidth, buttonHeight}});
  return layout;
}

int ButtonAt(const XrPanelLayout& layout, float x, float y)
{
  for (size_t i = 0; i < layout.buttons.size(); ++i)
  {
    const XrRect2Di& rect = layout.buttons[i];
    if (x >= static_cast<float>(rect.offset.x) &&
        x < static_cast<float>(rect.offset.x + rect.extent.width) &&
        y >= static_cast<float>(rect.offset.y) &&
        y < static_cast<float>(rect.offset.y + rect.extent.height))
      return static_cast<int>(i);
  }
  return -1;
}

XrOverlayPlacement PlaceActionPanel(const XrOverlayContext& context)
{
  const float s = std::sin(TILT_RADIANS);
  const float c = std::cos(TILT_RADIANS);

  // Upright, the quad faces -y with the text's top along -z, the direction the controller points
  // (a half turn about (0, 1, -1) / sqrt(2)). It is then turned about z by -TILT_RADIANS, which
  // takes the normal to (-s, -c, 0) and leaves the top on -z.
  const float k = 0.70710678f;
  const float half = TILT_RADIANS * 0.5f;
  const float sh = std::sin(half);
  const float ch = std::cos(half);
  const XrQuaternionf orientation{k * sh, k * ch, -k * ch, -k * sh};

  XrOverlayPlacement result;
  result.space = XrOverlaySpace::RIGHT_CONTROLLER;
  result.quad.pose.orientation = orientation;
  result.quad.pose.position = {-s * OFFSET_ALONG_NORMAL, -c * OFFSET_ALONG_NORMAL, -1 * OFFSET_UPDOWN};
  result.quad.size.width = context.placement.actionsWidth;
  const XrExtent2Di& image = context.imageRect.extent;
  result.quad.size.height =
      image.width > 0 ? context.placement.actionsWidth * static_cast<float>(image.height) /
                            static_cast<float>(image.width)
                      : 0.0f;
  return result;
}

std::optional<XrVector2f> IntersectQuad(const XrPosef& ray, const GuiQuad& quad)
{
  const XrVector3f direction = Rotate(ray.orientation, {0.0f, 0.0f, -1.0f});
  const XrVector3f normal = Rotate(quad.pose.orientation, {0.0f, 0.0f, 1.0f});

  const float facing = Dot(direction, normal);
  if (facing >= -1e-6f)
    return std::nullopt;

  const XrVector3f toPlane{quad.pose.position.x - ray.position.x,
                           quad.pose.position.y - ray.position.y,
                           quad.pose.position.z - ray.position.z};
  const float distance = Dot(toPlane, normal) / facing;
  if (distance <= 0.0f)
    return std::nullopt;

  const XrVector3f hit{ray.position.x + distance * direction.x - quad.pose.position.x,
                       ray.position.y + distance * direction.y - quad.pose.position.y,
                       ray.position.z + distance * direction.z - quad.pose.position.z};
  const XrQuaternionf inverse{-quad.pose.orientation.x, -quad.pose.orientation.y,
                              -quad.pose.orientation.z, quad.pose.orientation.w};
  const XrVector3f local = Rotate(inverse, hit);

  if (quad.size.width <= 0.0f || quad.size.height <= 0.0f ||
      std::fabs(local.x) > quad.size.width * 0.5f || std::fabs(local.y) > quad.size.height * 0.5f)
    return std::nullopt;

  return XrVector2f{local.x / quad.size.width + 0.5f, 0.5f - local.y / quad.size.height};
}

} // namespace KODI::WINDOWING::OPENXR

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

} // namespace KODI::WINDOWING::OPENXR

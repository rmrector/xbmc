/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/actions/XrActionPanelGeometry.h"

#include "windowing/openxr/overlays/XrPanelPose.h"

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
  return PlacePanelOnController(context.placement.actionsMount, context.placement.actionsWidth,
                                context.imageRect.extent);
}

} // namespace KODI::WINDOWING::OPENXR

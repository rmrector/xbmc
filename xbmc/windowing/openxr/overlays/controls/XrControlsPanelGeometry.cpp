/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/controls/XrControlsPanelGeometry.h"

#include "windowing/openxr/overlays/XrPanelPose.h"

#include <algorithm>
#include <cmath>

namespace KODI::WINDOWING::OPENXR
{

namespace
{
constexpr int PADDING = 32;
constexpr int CONTENT_WIDTH = 680;
constexpr int TIME_HEIGHT = 72;
constexpr int BAR_HEIGHT = 20;
constexpr int BUTTON_HEIGHT = 120;
constexpr int BUTTON_SPACING = 12;
constexpr int ROW_GAP = 20;
} // namespace

XrControlsLayout ComputeControlsLayout(size_t buttonCount,
                                       float scale,
                                       int textHeight,
                                       int minButtonWidth)
{
  const auto scaled = [scale](int value)
  { return std::max(1, static_cast<int>(std::lround(static_cast<float>(value) * scale))); };
  const int padding = scaled(PADDING);
  const int count = static_cast<int>(buttonCount);
  const int gap = scaled(ROW_GAP);
  const int spacing = scaled(BUTTON_SPACING);
  const int timeHeight = std::max(scaled(TIME_HEIGHT), textHeight * 3 / 2);
  const int buttonHeight = std::max(scaled(BUTTON_HEIGHT), textHeight * 2);
  // Wide enough for the labels; the panel grows past the default width only when they need it.
  const int buttonWidth = std::max((scaled(CONTENT_WIDTH) - std::max(count - 1, 0) * spacing) /
                                       std::max(count, 1),
                                   minButtonWidth);
  const int width = std::max(scaled(CONTENT_WIDTH),
                             count * buttonWidth + std::max(count - 1, 0) * spacing);

  XrControlsLayout layout;
  int y = padding;
  layout.time = {{padding, y}, {width, timeHeight}};
  y += layout.time.extent.height + gap;
  layout.bar = {{padding, y}, {width, scaled(BAR_HEIGHT)}};
  y += layout.bar.extent.height + gap;

  if (count > 0)
  {
    for (int i = 0; i < count; ++i)
      layout.buttons.push_back({{padding + i * (buttonWidth + spacing), y}, {buttonWidth, buttonHeight}});
  }
  y += buttonHeight;

  layout.size = {2 * padding + width, y + padding};
  return layout;
}

float ProgressFraction(int64_t timeMs, int64_t totalMs)
{
  if (totalMs <= 0)
    return 0.0f;
  return std::clamp(static_cast<float>(timeMs) / static_cast<float>(totalMs), 0.0f, 1.0f);
}

XrOverlayPlacement PlaceControlsPanel(const XrOverlayContext& context)
{
  return PlacePanelOnController(context.placement.controlsMount, context.placement.controlsWidth,
                                context.imageRect.extent);
}

} // namespace KODI::WINDOWING::OPENXR

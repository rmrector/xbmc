/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/overlays/XrOverlay.h"

#include <cstddef>
#include <vector>

namespace KODI::WINDOWING::OPENXR
{

//! The playback panel's rectangles in pixels from the top left of its image: the time text, the
//! progress bar and one row of buttons.
struct XrControlsLayout
{
  XrExtent2Di size{};
  XrRect2Di time{};
  XrRect2Di bar{};
  std::vector<XrRect2Di> buttons;
};

//! Sizes are those of a 2160 pixel high GUI times \p scale. The panel is as wide as the action
//! panel, so the same width setting gives both the same text size.
XrControlsLayout ComputeControlsLayout(size_t buttonCount,
                                       float scale = 1.0f,
                                       int textHeight = 0,
                                       int minButtonWidth = 0);

//! The part of the bar to fill, 0 to 1; 0 when the duration is unknown.
float ProgressFraction(int64_t timeMs, int64_t totalMs);

//! The panel is attached to a controller as the placement says (default: the left one, as a book).
XrOverlayPlacement PlaceControlsPanel(const XrOverlayContext& context);

} // namespace KODI::WINDOWING::OPENXR

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/overlays/XrOverlay.h"
#include "windowing/openxr/overlays/XrPanelRay.h"

#include <cstddef>
#include <vector>

namespace KODI::WINDOWING::OPENXR
{

//! The panel's size and the rectangle of each button, in pixels from the top left of its image.
struct XrPanelLayout
{
  XrExtent2Di size{};
  std::vector<XrRect2Di> buttons;
};

//! One column of buttons with padding around and between them. Sizes are those of a 2160 pixel
//! high GUI times \p scale.
XrPanelLayout ComputePanelLayout(size_t buttonCount, float scale = 1.0f);

//! The button that contains the point, or -1 for none (padding and gaps included).
int ButtonAt(const XrPanelLayout& layout, float x, float y);

//! The panel is attached to a controller as the placement says (default: the right one, as a book).
XrOverlayPlacement PlaceActionPanel(const XrOverlayContext& context);

} // namespace KODI::WINDOWING::OPENXR

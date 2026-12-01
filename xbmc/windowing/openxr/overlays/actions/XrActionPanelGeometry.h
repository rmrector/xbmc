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
#include <optional>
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

//! The panel hangs under the right controller's grip, tilted from -y towards -x.
XrOverlayPlacement PlaceActionPanel(const XrOverlayContext& context);

/*!
 * \brief Where a ray hits the front of a quad.
 * \param ray Pose of the ray origin; the ray runs along its -z axis. In the quad's space.
 * \return The point as fractions of the quad's width and height from its top left, or nothing when
 *         the ray misses or comes from behind.
 */
std::optional<XrVector2f> IntersectQuad(const XrPosef& ray, const GuiQuad& quad);

} // namespace KODI::WINDOWING::OPENXR

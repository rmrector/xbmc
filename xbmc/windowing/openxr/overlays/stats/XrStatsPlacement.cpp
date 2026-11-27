/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/stats/XrStatsPlacement.h"

namespace KODI::WINDOWING::OPENXR
{

XrOverlayPlacement PlaceStatsPanel(const XrOverlayContext& context)
{
  // Grip space: the quad is not rotated, so it faces +z and is seen when looking along -z, with
  // the top of the text towards +y.
  constexpr XrPosef POSE{{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.04f, 0.05f}};

  XrOverlayPlacement result;
  result.space = XrOverlaySpace::LEFT_CONTROLLER;
  result.quad.pose = POSE;
  result.quad.size.width = context.placement.statsWidth;
  const XrExtent2Di& image = context.imageRect.extent;
  result.quad.size.height =
      image.width > 0 ? context.placement.statsWidth * static_cast<float>(image.height) /
                            static_cast<float>(image.width)
                      : 0.0f;
  return result;
}

} // namespace KODI::WINDOWING::OPENXR

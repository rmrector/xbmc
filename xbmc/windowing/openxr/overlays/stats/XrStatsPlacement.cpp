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
  // Without a floor level the floor is taken to be a standing eye height below the origin.
  constexpr float FALLBACK_FLOOR_HEIGHT = -1.6f;

  const XrPlacement& placement = context.placement;
  const XrRect2Di strip = ComputeStatsImageRect(context.imageWidth, context.imageHeight,
                                                context.imageOriginBottomLeft);

  XrOverlayPlacement result;
  result.space = XrOverlaySpace::FLOOR;
  result.quad = ComputeFloorQuad(placement.screenDistance, placement.statsDistance,
                                 placement.statsWidth, placement.statsTilt,
                                 context.hasFloorSpace ? 0.0f : FALLBACK_FLOOR_HEIGHT,
                                 strip.extent.width, strip.extent.height);
  result.imageRect = strip;
  return result;
}

} // namespace KODI::WINDOWING::OPENXR

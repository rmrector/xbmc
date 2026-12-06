/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/stats/XrStatsPlacement.h"

#include "windowing/openxr/overlays/XrPanelPose.h"

namespace KODI::WINDOWING::OPENXR
{

XrOverlayPlacement PlaceStatsPanel(const XrOverlayContext& context)
{
  return PlacePanelOnController(context.placement.statsMount, context.placement.statsWidth,
                                context.imageRect.extent);
}

} // namespace KODI::WINDOWING::OPENXR

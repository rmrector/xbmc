/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/overlays/XrOverlay.h"

namespace KODI::WINDOWING::OPENXR
{

//! The statistics panel lies on the floor in front of the screen; only its text strip is shown.
XrOverlayPlacement PlaceStatsPanel(const XrOverlayContext& context);

} // namespace KODI::WINDOWING::OPENXR

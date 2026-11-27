/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/output/XrQuadLayout.h"

namespace KODI::WINDOWING::OPENXR
{

//! Where the layers sit; lengths in meters.
struct XrPlacement
{
  float screenWidth{3.2f};
  float screenDistance{2.5f};
  LayerOffsets layerOffsets{0.1f, 0.2f};
  //! Width of the statistics layer on the floor.
  float statsWidth{2.0f};
  //! How far in front of the screen the statistics layer's near edge is.
  float statsDistance{1.0f};
  //! Angle in degrees from lying flat on the floor.
  float statsTilt{0.0f};
  //! How strongly a skin depth moves a control towards the viewer.
  float depthComfort{0.3f};
};

} // namespace KODI::WINDOWING::OPENXR

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <array>

#include <openxr/openxr.h>

namespace KODI::WINDOWING::OPENXR
{

//! Half the distance between two eye positions, in meters; 0 if they coincide.
float ComputeHalfIpd(const std::array<XrView, 2>& views);

struct DisparityParams
{
  //! Half the interpupillary distance in meters.
  float halfIpd;
  //! Quad width in meters.
  float quadWidth;
  //! GUI render width in pixels.
  int guiWidth;
  //! How strongly a skin depth moves a control towards the viewer.
  float comfort;
};

/*!
 * \brief Horizontal shift of a GUI control for the left eye, in GUI pixels.
 *
 * A control tagged with skin depth \p depth appears at (1 - depth * comfort) times the quad
 * distance. Positive depth is nearer and shifts the left eye image right; the right eye shifts the
 * same amount the other way. depth * comfort is limited to MAX_DEPTH_FACTOR so a large depth cannot
 * pull the control to the eyes.
 */
float ComputeGuiShiftPixels(float depth, const DisparityParams& params);

constexpr float MAX_DEPTH_FACTOR = 0.75f;

} // namespace KODI::WINDOWING::OPENXR

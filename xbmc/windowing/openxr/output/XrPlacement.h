/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/input/XrHaptics.h"
#include "windowing/openxr/output/XrPanelMount.h"
#include "windowing/openxr/output/XrQuadLayout.h"

namespace KODI::WINDOWING::OPENXR
{

//! Where the layers sit; lengths in meters.
struct XrPlacement
{
  float screenWidth{3.2f};
  float screenDistance{2.5f};
  //! Degrees the screen is orbited up (positive) or down about the LOCAL origin.
  float screenPitch{0.0f};
  LayerOffsets layerOffsets{0.1f, 0.2f};
  //! Curvature of the video, subtitle and GUI layers, 0 (flat) to 1; see ComputeLayerCylinder.
  float curvature{0.0f};
  //! Width of the statistics layer on the controller.
  float statsWidth{0.3f};
  //! Width of the action panel on its controller.
  float actionsWidth{0.2f};
  //! Width of the playback controls panel. Both panels are the same number of pixels wide, so
  //! one width gives their text the same size.
  float controlsWidth{0.2f};
  //! Where each panel is attached to a controller.
  XrPanelMount statsMount{XrHand::LEFT, XrPanelPose::UNDERSIDE};
  XrPanelMount actionsMount{XrHand::RIGHT, XrPanelPose::BOOK};
  XrPanelMount controlsMount{XrHand::LEFT, XrPanelPose::BOOK};
  //! Scaling of the pulses of pointing at panels.
  XrHapticTuning haptics;
  //! Multiplies the angle a panel may be turned away from the viewer and still show; 1 is
  //! the default of ComputePanelOpacity.
  float visibilityTurn{1.0f};
  //! How strongly a skin depth moves a control towards the viewer.
  float depthComfort{0.3f};
  //! The headset shows its surroundings behind the layers (alpha blend mode).
  bool passthrough{false};
  //! How much the surroundings are darkened while passthrough is on, 0 to 1.
  float dimming{0.0f};
};

} // namespace KODI::WINDOWING::OPENXR

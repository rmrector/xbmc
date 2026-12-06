/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/output/XrPanelMount.h"
#include "windowing/openxr/overlays/XrOverlay.h"

namespace KODI::WINDOWING::OPENXR
{

//! The overlay space of a controller's grip.
constexpr XrOverlaySpace SpaceOfHand(XrHand hand)
{
  return hand == XrHand::LEFT ? XrOverlaySpace::LEFT_CONTROLLER : XrOverlaySpace::RIGHT_CONTROLLER;
}

/*!
 * \brief Places a panel on a controller's grip.
 *
 * Grip space: the controller points along -z, +y is up when it is held upright, and +x is the same
 * side for both hands. The panel's text reads normally for the viewer in every mounting.
 *
 * - BOOK: the page's left edge (as the viewer reads it) is anchored just beside the controller
 *   and the page extends away to the right, tilted 45 degrees about the controller's axis, with
 *   its top along the way the controller points. The left hand's mount is the mirror image of
 *   the right hand's across the controller's x = 0 plane, so the page extends to the other side
 *   and its anchored edge is the one the viewer reads on the right.
 * - UNDERSIDE: centered 5 cm behind the grip, facing +z, top towards +y. The same for both hands.
 *
 * \param mount Hand and pose.
 * \param width Width of the quad in meters; its height follows \p image.
 * \param image The part of the overlay's image that is shown.
 */
XrOverlayPlacement PlacePanelOnController(const XrPanelMount& mount,
                                          float width,
                                          const XrExtent2Di& image);

} // namespace KODI::WINDOWING::OPENXR

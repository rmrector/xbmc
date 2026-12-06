/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/input/XrHaptics.h"

#include <array>
#include <optional>

#include <openxr/openxr.h>

namespace KODI::WINDOWING::OPENXR
{

//! How a panel is held on a controller.
enum class XrPanelPose
{
  //! Held out to the side like an open book: its edge nearest the controller is at the controller,
  //! the page extends away from it, tilted towards the viewer.
  BOOK,
  //! On the underside of the controller (the side facing the viewer when the controller points
  //! away), centered on the grip, unrotated.
  UNDERSIDE,
};

//! Which controller a panel is attached to and how.
struct XrPanelMount
{
  XrHand hand{XrHand::LEFT};
  XrPanelPose pose{XrPanelPose::BOOK};

  bool operator==(const XrPanelMount&) const = default;
};

/*!
 * \brief For each controller, the aim pose of the other controller in its grip space, when both
 *        are tracked. Indexed by XrHand: the entry of a panel's hand is what points at the panel.
 */
using XrControllerPointers = std::array<std::optional<XrPosef>, 2>;

//! The controller that points at a panel on \p hand.
constexpr XrHand PointingHand(XrHand hand)
{
  return hand == XrHand::LEFT ? XrHand::RIGHT : XrHand::LEFT;
}

/*!
 * \brief The mount of a setting value: 0 left book, 1 left underside, 2 right book, 3 right
 *        underside (the values of the pose settings in system/settings/openxr.xml).
 * \return \p fallback for any other value.
 */
constexpr XrPanelMount MountFromSetting(int value, const XrPanelMount& fallback)
{
  if (value < 0 || value > 3)
    return fallback;
  return {value < 2 ? XrHand::LEFT : XrHand::RIGHT,
          value % 2 == 0 ? XrPanelPose::BOOK : XrPanelPose::UNDERSIDE};
}

} // namespace KODI::WINDOWING::OPENXR

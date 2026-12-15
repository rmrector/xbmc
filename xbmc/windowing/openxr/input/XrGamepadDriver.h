/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/input/XrInputBindings.h"

#include <array>
#include <utility>
#include <vector>

namespace KODI::WINDOWING::OPENXR
{

//! Driver indexes of the virtual joystick, derived from the action table (see XR_INPUT_ACTIONS).
constexpr unsigned int XR_DRIVER_BUTTON_COUNT = XR_GAMEPAD_BUTTON_COUNT;
constexpr unsigned int XR_DRIVER_AXIS_COUNT =
    static_cast<unsigned int>(XR_GAMEPAD_TRIGGER_COUNT + 2 * XR_GAMEPAD_STICK_COUNT);

constexpr unsigned int GetTriggerAxis(size_t trigger)
{
  return static_cast<unsigned int>(trigger);
}

constexpr unsigned int GetStickAxisX(size_t stick)
{
  return static_cast<unsigned int>(XR_GAMEPAD_TRIGGER_COUNT + 2 * stick);
}

constexpr unsigned int GetStickAxisY(size_t stick)
{
  return GetStickAxisX(stick) + 1;
}

//! What differs between two gamepad states, as driver indexes and new values.
struct XrDriverChanges
{
  std::vector<std::pair<unsigned int, bool>> buttons;
  std::vector<std::pair<unsigned int, float>> axes;

  bool Empty() const { return buttons.empty() && axes.empty(); }
};

/*!
 * \brief Axis values of a state by driver axis index. Stick y is positive up.
 */
std::array<float, XR_DRIVER_AXIS_COUNT> GetDriverAxes(const XrGamepadState& state);

XrDriverChanges GetDriverChanges(const XrGamepadState& previous, const XrGamepadState& current);

} // namespace KODI::WINDOWING::OPENXR

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/input/XrGamepadDriver.h"

namespace KODI::WINDOWING::OPENXR
{

std::array<float, XR_DRIVER_AXIS_COUNT> GetDriverAxes(const XrGamepadState& state)
{
  std::array<float, XR_DRIVER_AXIS_COUNT> axes{};
  const auto set = [&axes](XrDriverAxis axis, float value)
  { axes[static_cast<size_t>(axis)] = value; };

  set(XrDriverAxis::TriggerLeft, state.triggers[XR_GAMEPAD_LEFT]);
  set(XrDriverAxis::TriggerRight, state.triggers[XR_GAMEPAD_RIGHT]);
  set(XrDriverAxis::StickLeftX, state.sticks[XR_GAMEPAD_LEFT].x);
  set(XrDriverAxis::StickLeftY, state.sticks[XR_GAMEPAD_LEFT].y);
  set(XrDriverAxis::StickRightX, state.sticks[XR_GAMEPAD_RIGHT].x);
  set(XrDriverAxis::StickRightY, state.sticks[XR_GAMEPAD_RIGHT].y);
  return axes;
}

XrDriverChanges GetDriverChanges(const XrGamepadState& previous, const XrGamepadState& current)
{
  XrDriverChanges changes;

  for (unsigned int i = 0; i < XR_DRIVER_BUTTON_COUNT; ++i)
  {
    if (previous.buttons[i] != current.buttons[i])
      changes.buttons.emplace_back(i, current.buttons[i]);
  }

  const auto before = GetDriverAxes(previous);
  const auto after = GetDriverAxes(current);
  for (unsigned int i = 0; i < XR_DRIVER_AXIS_COUNT; ++i)
  {
    if (before[i] != after[i])
      changes.axes.emplace_back(i, after[i]);
  }

  return changes;
}

} // namespace KODI::WINDOWING::OPENXR

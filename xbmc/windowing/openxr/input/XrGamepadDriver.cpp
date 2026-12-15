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
  for (size_t i = 0; i < XR_GAMEPAD_TRIGGER_COUNT; ++i)
    axes[GetTriggerAxis(i)] = state.triggers[i];
  for (size_t i = 0; i < XR_GAMEPAD_STICK_COUNT; ++i)
  {
    axes[GetStickAxisX(i)] = state.sticks[i].x;
    axes[GetStickAxisY(i)] = state.sticks[i].y;
  }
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

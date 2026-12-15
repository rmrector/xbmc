/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <openxr/openxr.h>

#include <array>
#include <cstddef>
#include <span>

namespace KODI::WINDOWING::OPENXR
{

constexpr size_t XR_GAMEPAD_LEFT = 0;
constexpr size_t XR_GAMEPAD_RIGHT = 1;

/*!
 * \brief A gamepad input the runtime reports to Kodi.
 *
 * The feature is a game.controller.default feature name and is also the OpenXR action name.
 */
struct XrInputAction
{
  const char* feature;
  XrActionType type;
};

/*!
 * \brief The single table of gamepad inputs.
 *
 * The virtual joystick's driver indexes follow it: buttons are the boolean entries in table order,
 * axes are the triggers, then the sticks (two axes each).
 */
inline constexpr std::array XR_INPUT_ACTIONS{
    XrInputAction{"a", XR_ACTION_TYPE_BOOLEAN_INPUT},
    XrInputAction{"b", XR_ACTION_TYPE_BOOLEAN_INPUT},
    XrInputAction{"x", XR_ACTION_TYPE_BOOLEAN_INPUT},
    XrInputAction{"y", XR_ACTION_TYPE_BOOLEAN_INPUT},
    XrInputAction{"start", XR_ACTION_TYPE_BOOLEAN_INPUT},
    XrInputAction{"back", XR_ACTION_TYPE_BOOLEAN_INPUT},
    XrInputAction{"up", XR_ACTION_TYPE_BOOLEAN_INPUT},
    XrInputAction{"down", XR_ACTION_TYPE_BOOLEAN_INPUT},
    XrInputAction{"left", XR_ACTION_TYPE_BOOLEAN_INPUT},
    XrInputAction{"right", XR_ACTION_TYPE_BOOLEAN_INPUT},
    XrInputAction{"leftbumper", XR_ACTION_TYPE_BOOLEAN_INPUT},
    XrInputAction{"rightbumper", XR_ACTION_TYPE_BOOLEAN_INPUT},
    XrInputAction{"leftthumb", XR_ACTION_TYPE_BOOLEAN_INPUT},
    XrInputAction{"rightthumb", XR_ACTION_TYPE_BOOLEAN_INPUT},
    XrInputAction{"lefttrigger", XR_ACTION_TYPE_FLOAT_INPUT},
    XrInputAction{"righttrigger", XR_ACTION_TYPE_FLOAT_INPUT},
    XrInputAction{"leftstick", XR_ACTION_TYPE_VECTOR2F_INPUT},
    XrInputAction{"rightstick", XR_ACTION_TYPE_VECTOR2F_INPUT},
};

constexpr size_t CountActions(XrActionType type)
{
  size_t count = 0;
  for (const XrInputAction& action : XR_INPUT_ACTIONS)
    count += action.type == type ? 1 : 0;
  return count;
}

constexpr size_t XR_GAMEPAD_BUTTON_COUNT = CountActions(XR_ACTION_TYPE_BOOLEAN_INPUT);
constexpr size_t XR_GAMEPAD_TRIGGER_COUNT = CountActions(XR_ACTION_TYPE_FLOAT_INPUT);
constexpr size_t XR_GAMEPAD_STICK_COUNT = CountActions(XR_ACTION_TYPE_VECTOR2F_INPUT);

/*!
 * \brief Position of a table entry among the entries of its own type.
 *
 * That is the entry's button, trigger or stick index in XrGamepadState.
 */
constexpr size_t GetTypeIndex(size_t tableIndex)
{
  size_t index = 0;
  for (size_t i = 0; i < tableIndex; ++i)
    index += XR_INPUT_ACTIONS[i].type == XR_INPUT_ACTIONS[tableIndex].type ? 1 : 0;
  return index;
}

//! Input values after one sync. An action the runtime reports inactive reads as released/zero.
struct XrGamepadState
{
  std::array<bool, XR_GAMEPAD_BUTTON_COUNT> buttons{};
  //! 0..1, in table order.
  std::array<float, XR_GAMEPAD_TRIGGER_COUNT> triggers{};
  //! Each axis -1..1, y up, in table order.
  std::array<XrVector2f, XR_GAMEPAD_STICK_COUNT> sticks{};
};

inline std::span<const XrInputAction> GetInputActions()
{
  return XR_INPUT_ACTIONS;
}

} // namespace KODI::WINDOWING::OPENXR

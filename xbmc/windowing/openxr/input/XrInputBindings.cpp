/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/input/XrInputBindings.h"

#include <array>

namespace KODI::WINDOWING::OPENXR
{

namespace
{
constexpr std::array ACTIONS{
    XrInputAction{"a", "A", XR_ACTION_TYPE_BOOLEAN_INPUT, static_cast<size_t>(XrGamepadButton::A)},
    XrInputAction{"b", "B", XR_ACTION_TYPE_BOOLEAN_INPUT, static_cast<size_t>(XrGamepadButton::B)},
    XrInputAction{"x", "X", XR_ACTION_TYPE_BOOLEAN_INPUT, static_cast<size_t>(XrGamepadButton::X)},
    XrInputAction{"y", "Y", XR_ACTION_TYPE_BOOLEAN_INPUT, static_cast<size_t>(XrGamepadButton::Y)},
    XrInputAction{"menu", "Menu", XR_ACTION_TYPE_BOOLEAN_INPUT, static_cast<size_t>(XrGamepadButton::Menu)},
    XrInputAction{"view", "View", XR_ACTION_TYPE_BOOLEAN_INPUT, static_cast<size_t>(XrGamepadButton::View)},
    XrInputAction{"dpad_up", "D-pad up", XR_ACTION_TYPE_BOOLEAN_INPUT, static_cast<size_t>(XrGamepadButton::DpadUp)},
    XrInputAction{"dpad_down", "D-pad down", XR_ACTION_TYPE_BOOLEAN_INPUT, static_cast<size_t>(XrGamepadButton::DpadDown)},
    XrInputAction{"dpad_left", "D-pad left", XR_ACTION_TYPE_BOOLEAN_INPUT, static_cast<size_t>(XrGamepadButton::DpadLeft)},
    XrInputAction{"dpad_right", "D-pad right", XR_ACTION_TYPE_BOOLEAN_INPUT, static_cast<size_t>(XrGamepadButton::DpadRight)},
    XrInputAction{"shoulder_l", "Left shoulder", XR_ACTION_TYPE_BOOLEAN_INPUT, static_cast<size_t>(XrGamepadButton::ShoulderLeft)},
    XrInputAction{"shoulder_r", "Right shoulder", XR_ACTION_TYPE_BOOLEAN_INPUT, static_cast<size_t>(XrGamepadButton::ShoulderRight)},
    XrInputAction{"stick_l_click", "Left stick click", XR_ACTION_TYPE_BOOLEAN_INPUT, static_cast<size_t>(XrGamepadButton::StickLeftClick)},
    XrInputAction{"stick_r_click", "Right stick click", XR_ACTION_TYPE_BOOLEAN_INPUT, static_cast<size_t>(XrGamepadButton::StickRightClick)},
    XrInputAction{"trigger_l", "Left trigger", XR_ACTION_TYPE_FLOAT_INPUT, XR_GAMEPAD_LEFT},
    XrInputAction{"trigger_r", "Right trigger", XR_ACTION_TYPE_FLOAT_INPUT, XR_GAMEPAD_RIGHT},
    XrInputAction{"stick_l", "Left stick", XR_ACTION_TYPE_VECTOR2F_INPUT, XR_GAMEPAD_LEFT},
    XrInputAction{"stick_r", "Right stick", XR_ACTION_TYPE_VECTOR2F_INPUT, XR_GAMEPAD_RIGHT},
};

// Paths from Valve's Steam Frame input documentation.
constexpr std::array FRAME_BINDINGS{
    XrInputBinding{"a", "/user/hand/right/input/a/click"},
    XrInputBinding{"b", "/user/hand/right/input/b/click"},
    XrInputBinding{"x", "/user/hand/right/input/x/click"},
    XrInputBinding{"y", "/user/hand/right/input/y/click"},
    XrInputBinding{"menu", "/user/hand/right/input/menu/click"},
    XrInputBinding{"view", "/user/hand/left/input/view/click"},
    XrInputBinding{"dpad_up", "/user/hand/left/input/dpad_up/click"},
    XrInputBinding{"dpad_down", "/user/hand/left/input/dpad_down/click"},
    XrInputBinding{"dpad_left", "/user/hand/left/input/dpad_left/click"},
    XrInputBinding{"dpad_right", "/user/hand/left/input/dpad_right/click"},
    XrInputBinding{"shoulder_l", "/user/hand/left/input/bumper/click"},
    XrInputBinding{"shoulder_r", "/user/hand/right/input/bumper/click"},
    XrInputBinding{"stick_l_click", "/user/hand/left/input/thumbstick/click"},
    XrInputBinding{"stick_r_click", "/user/hand/right/input/thumbstick/click"},
    XrInputBinding{"trigger_l", "/user/hand/left/input/trigger/value"},
    XrInputBinding{"trigger_r", "/user/hand/right/input/trigger/value"},
    XrInputBinding{"stick_l", "/user/hand/left/input/thumbstick"},
    XrInputBinding{"stick_r", "/user/hand/right/input/thumbstick"},
};

constexpr std::array TOUCH_BINDINGS{
    XrInputBinding{"a", "/user/hand/right/input/a/click"},
    XrInputBinding{"b", "/user/hand/right/input/b/click"},
    XrInputBinding{"x", "/user/hand/left/input/x/click"},
    XrInputBinding{"y", "/user/hand/left/input/y/click"},
    XrInputBinding{"menu", "/user/hand/left/input/menu/click"},
    XrInputBinding{"shoulder_l", "/user/hand/left/input/squeeze/value"},
    XrInputBinding{"shoulder_r", "/user/hand/right/input/squeeze/value"},
    XrInputBinding{"stick_l_click", "/user/hand/left/input/thumbstick/click"},
    XrInputBinding{"stick_r_click", "/user/hand/right/input/thumbstick/click"},
    XrInputBinding{"trigger_l", "/user/hand/left/input/trigger/value"},
    XrInputBinding{"trigger_r", "/user/hand/right/input/trigger/value"},
    XrInputBinding{"stick_l", "/user/hand/left/input/thumbstick"},
    XrInputBinding{"stick_r", "/user/hand/right/input/thumbstick"},
};

constexpr std::array PROFILES{
    XrInputProfile{"/interaction_profiles/valve/frame_controller_valve",
                   XR_VALVE_FRAME_CONTROLLER_EXTENSION, FRAME_BINDINGS},
    XrInputProfile{"/interaction_profiles/oculus/touch_controller", nullptr, TOUCH_BINDINGS},
};
} // namespace

std::span<const XrInputAction> GetInputActions()
{
  return ACTIONS;
}

std::span<const XrInputProfile> GetInputProfiles()
{
  return PROFILES;
}

} // namespace KODI::WINDOWING::OPENXR

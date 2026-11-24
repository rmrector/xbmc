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

//! Not part of the Khronos headers.
constexpr const char* XR_VALVE_FRAME_CONTROLLER_EXTENSION = "XR_VALVE_frame_controller_interaction";

enum class XrGamepadButton : size_t
{
  A,
  B,
  X,
  Y,
  Menu,
  View,
  DpadUp,
  DpadDown,
  DpadLeft,
  DpadRight,
  ShoulderLeft,
  ShoulderRight,
  StickLeftClick,
  StickRightClick,
  Count,
};

constexpr size_t XR_GAMEPAD_BUTTON_COUNT = static_cast<size_t>(XrGamepadButton::Count);
constexpr size_t XR_GAMEPAD_LEFT = 0;
constexpr size_t XR_GAMEPAD_RIGHT = 1;

//! Input values after one sync. An action the runtime reports inactive reads as released/zero.
struct XrGamepadState
{
  std::array<bool, XR_GAMEPAD_BUTTON_COUNT> buttons{};
  //! Indexed by XR_GAMEPAD_LEFT / XR_GAMEPAD_RIGHT, 0..1.
  std::array<float, 2> triggers{};
  //! Indexed by XR_GAMEPAD_LEFT / XR_GAMEPAD_RIGHT, each axis -1..1, y up.
  std::array<XrVector2f, 2> sticks{};
};

//! A gamepad-style input the runtime reports to Kodi.
struct XrInputAction
{
  const char* name;
  //! Shown in the runtime's binding UI.
  const char* localizedName;
  XrActionType type;
  //! A boolean action's XrGamepadButton, or the hand of a trigger or stick.
  size_t slot;
};

struct XrInputBinding
{
  const char* action;
  const char* path;
};

struct XrInputProfile
{
  const char* path;
  //! Extension the instance needs for the profile, or nullptr when it is core.
  const char* extension;
  std::span<const XrInputBinding> bindings;
};

std::span<const XrInputAction> GetInputActions();
std::span<const XrInputProfile> GetInputProfiles();

} // namespace KODI::WINDOWING::OPENXR

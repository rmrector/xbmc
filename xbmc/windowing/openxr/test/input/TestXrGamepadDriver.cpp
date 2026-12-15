/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/input/XrGamepadDriver.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
// Table positions of the features used below.
constexpr unsigned int BUTTON_A = 0;
constexpr unsigned int BUTTON_B = 1;
constexpr unsigned int BUTTON_UP = 6;
} // namespace

TEST(TestXrGamepadDriver, DriverIndexesFollowTheActionTable)
{
  const auto actions = GetInputActions();
  size_t buttons = 0;
  for (size_t i = 0; i < actions.size(); ++i)
  {
    if (actions[i].type == XR_ACTION_TYPE_BOOLEAN_INPUT)
      EXPECT_EQ(GetTypeIndex(i), buttons++) << actions[i].feature;
  }
  EXPECT_EQ(buttons, XR_DRIVER_BUTTON_COUNT);

  EXPECT_EQ(GetTypeIndex(14), 0u); // lefttrigger
  EXPECT_EQ(GetTypeIndex(15), 1u); // righttrigger
  EXPECT_EQ(GetTypeIndex(16), 0u); // leftstick
  EXPECT_EQ(GetTypeIndex(17), 1u); // rightstick

  EXPECT_EQ(GetTriggerAxis(0), 0u);
  EXPECT_EQ(GetTriggerAxis(1), 1u);
  EXPECT_EQ(GetStickAxisX(0), 2u);
  EXPECT_EQ(GetStickAxisY(0), 3u);
  EXPECT_EQ(GetStickAxisX(1), 4u);
  EXPECT_EQ(GetStickAxisY(1), 5u);
  EXPECT_EQ(XR_DRIVER_AXIS_COUNT, 6u);
}

TEST(TestXrGamepadDriver, AxesFollowTheDriverLayout)
{
  XrGamepadState state;
  state.triggers = {0.25f, 0.75f};
  state.sticks[XR_GAMEPAD_LEFT] = {-0.5f, 0.5f};
  state.sticks[XR_GAMEPAD_RIGHT] = {1.0f, -1.0f};

  const auto axes = GetDriverAxes(state);
  EXPECT_FLOAT_EQ(axes[GetTriggerAxis(XR_GAMEPAD_LEFT)], 0.25f);
  EXPECT_FLOAT_EQ(axes[GetTriggerAxis(XR_GAMEPAD_RIGHT)], 0.75f);
  EXPECT_FLOAT_EQ(axes[GetStickAxisX(XR_GAMEPAD_LEFT)], -0.5f);
  EXPECT_FLOAT_EQ(axes[GetStickAxisY(XR_GAMEPAD_LEFT)], 0.5f);
  EXPECT_FLOAT_EQ(axes[GetStickAxisX(XR_GAMEPAD_RIGHT)], 1.0f);
  EXPECT_FLOAT_EQ(axes[GetStickAxisY(XR_GAMEPAD_RIGHT)], -1.0f);
}

TEST(TestXrGamepadDriver, IdenticalStatesHaveNoChanges)
{
  XrGamepadState state;
  state.buttons[BUTTON_A] = true;
  state.triggers[XR_GAMEPAD_LEFT] = 0.5f;

  EXPECT_TRUE(GetDriverChanges(state, state).Empty());
}

TEST(TestXrGamepadDriver, ReportsPressAndReleaseOfOnlyTheChangedButtons)
{
  XrGamepadState released;
  XrGamepadState pressed;
  pressed.buttons[BUTTON_B] = true;
  pressed.buttons[BUTTON_UP] = true;

  const XrDriverChanges down = GetDriverChanges(released, pressed);
  ASSERT_EQ(down.buttons.size(), 2u);
  EXPECT_EQ(down.buttons[0], (std::pair<unsigned int, bool>{BUTTON_B, true}));
  EXPECT_EQ(down.buttons[1], (std::pair<unsigned int, bool>{BUTTON_UP, true}));
  EXPECT_TRUE(down.axes.empty());

  const XrDriverChanges up = GetDriverChanges(pressed, released);
  ASSERT_EQ(up.buttons.size(), 2u);
  EXPECT_FALSE(up.buttons[0].second);
  EXPECT_FALSE(up.buttons[1].second);
}

TEST(TestXrGamepadDriver, ReportsChangedAxesWithTheirNewValue)
{
  XrGamepadState before;
  XrGamepadState after = before;
  after.triggers[XR_GAMEPAD_RIGHT] = 0.5f;
  after.sticks[XR_GAMEPAD_LEFT].y = -1.0f;

  const XrDriverChanges changes = GetDriverChanges(before, after);
  EXPECT_TRUE(changes.buttons.empty());
  ASSERT_EQ(changes.axes.size(), 2u);
  EXPECT_EQ(changes.axes[0].first, GetTriggerAxis(XR_GAMEPAD_RIGHT));
  EXPECT_FLOAT_EQ(changes.axes[0].second, 0.5f);
  EXPECT_EQ(changes.axes[1].first, GetStickAxisY(XR_GAMEPAD_LEFT));
  EXPECT_FLOAT_EQ(changes.axes[1].second, -1.0f);
}

TEST(TestXrGamepadDriver, NeutralStateReleasesEverythingHeld)
{
  XrGamepadState held;
  held.buttons.fill(true);
  held.triggers = {1.0f, 1.0f};
  held.sticks = {XrVector2f{1.0f, 1.0f}, XrVector2f{-1.0f, -1.0f}};

  const XrDriverChanges changes = GetDriverChanges(held, {});
  EXPECT_EQ(changes.buttons.size(), XR_DRIVER_BUTTON_COUNT);
  EXPECT_EQ(changes.axes.size(), XR_DRIVER_AXIS_COUNT);
  for (const auto& [index, pressed] : changes.buttons)
    EXPECT_FALSE(pressed);
  for (const auto& [index, position] : changes.axes)
    EXPECT_FLOAT_EQ(position, 0.0f);
}

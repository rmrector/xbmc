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
constexpr unsigned int Index(XrGamepadButton button)
{
  return static_cast<unsigned int>(button);
}

constexpr unsigned int Index(XrDriverAxis axis)
{
  return static_cast<unsigned int>(axis);
}
} // namespace

TEST(TestXrGamepadDriver, AxesFollowTheDriverLayout)
{
  XrGamepadState state;
  state.triggers = {0.25f, 0.75f};
  state.sticks[XR_GAMEPAD_LEFT] = {-0.5f, 0.5f};
  state.sticks[XR_GAMEPAD_RIGHT] = {1.0f, -1.0f};

  const auto axes = GetDriverAxes(state);
  EXPECT_FLOAT_EQ(axes[Index(XrDriverAxis::TriggerLeft)], 0.25f);
  EXPECT_FLOAT_EQ(axes[Index(XrDriverAxis::TriggerRight)], 0.75f);
  EXPECT_FLOAT_EQ(axes[Index(XrDriverAxis::StickLeftX)], -0.5f);
  EXPECT_FLOAT_EQ(axes[Index(XrDriverAxis::StickLeftY)], 0.5f);
  EXPECT_FLOAT_EQ(axes[Index(XrDriverAxis::StickRightX)], 1.0f);
  EXPECT_FLOAT_EQ(axes[Index(XrDriverAxis::StickRightY)], -1.0f);
}

TEST(TestXrGamepadDriver, IdenticalStatesHaveNoChanges)
{
  XrGamepadState state;
  state.buttons[Index(XrGamepadButton::A)] = true;
  state.triggers[XR_GAMEPAD_LEFT] = 0.5f;

  EXPECT_TRUE(GetDriverChanges(state, state).Empty());
}

TEST(TestXrGamepadDriver, ReportsPressAndReleaseOfOnlyTheChangedButtons)
{
  XrGamepadState released;
  XrGamepadState pressed;
  pressed.buttons[Index(XrGamepadButton::B)] = true;
  pressed.buttons[Index(XrGamepadButton::DpadUp)] = true;

  const XrDriverChanges down = GetDriverChanges(released, pressed);
  ASSERT_EQ(down.buttons.size(), 2u);
  EXPECT_EQ(down.buttons[0], (std::pair<unsigned int, bool>{Index(XrGamepadButton::B), true}));
  EXPECT_EQ(down.buttons[1], (std::pair<unsigned int, bool>{Index(XrGamepadButton::DpadUp), true}));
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
  EXPECT_EQ(changes.axes[0].first, Index(XrDriverAxis::TriggerRight));
  EXPECT_FLOAT_EQ(changes.axes[0].second, 0.5f);
  EXPECT_EQ(changes.axes[1].first, Index(XrDriverAxis::StickLeftY));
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

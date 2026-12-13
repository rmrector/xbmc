/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/XrPanelPointer.h"

#include <vector>

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
// Three 100x40 targets, 10 apart, with 10 pixels of padding around them. 0.75 of the smaller side
// (40) is 30, the share of it a press can drift; 0.15 is 6, the hover margin.
const XrVector2f ON_FIRST{50.0f, 30.0f};
const XrVector2f ON_SECOND{50.0f, 80.0f};
const XrVector2f ON_THIRD{50.0f, 130.0f};
const XrVector2f IN_GAP{50.0f, 55.0f};
const XrVector2f IN_PADDING{5.0f, 5.0f};
const XrVector2f OFF_PANEL{500.0f, 500.0f};

class TestXrPanelPointer : public ::testing::Test
{
protected:
  XrPointerResult Update(std::optional<XrVector2f> hit, float trigger, double step = 0.1)
  {
    m_time += step;
    XrPointerInput input;
    input.targets = m_targets;
    input.size = {120, 160};
    input.hit = hit;
    input.trigger = trigger;
    input.time = m_time;
    return m_pointer.Update(input);
  }

  CXrPanelPointer m_pointer;
  double m_time{0.0};
  std::vector<XrRect2Di> m_targets{
      {{10, 10}, {100, 40}}, {{10, 60}, {100, 40}}, {{10, 110}, {100, 40}}};
};
} // namespace

TEST_F(TestXrPanelPointer, HoverFollowsTheTargetOnlyWhileOnThePanel)
{
  EXPECT_EQ(Update(ON_THIRD, 0.0f).hover, 2);
  EXPECT_EQ(Update(IN_PADDING, 0.0f).hover, -1);
  EXPECT_EQ(Update(OFF_PANEL, 0.0f).hover, -1);
  EXPECT_EQ(Update(std::nullopt, 0.0f).hover, -1);
}

TEST_F(TestXrPanelPointer, CursorIsTheHitWhileOnThePanel)
{
  ASSERT_TRUE(Update(IN_PADDING, 0.0f).cursor);
  EXPECT_FLOAT_EQ(Update(ON_FIRST, 0.0f).cursor->y, 30.0f);
  EXPECT_FALSE(Update(OFF_PANEL, 0.0f).cursor);
}

TEST_F(TestXrPanelPointer, TriggerPressesOnTheWayDownAndActivatesOnRelease)
{
  Update(ON_SECOND, 0.2f);

  const XrPointerResult down = Update(ON_SECOND, 0.9f);
  EXPECT_EQ(down.event, XrPointerEvent::PRESS);
  EXPECT_EQ(down.pressed, 1);
  EXPECT_EQ(down.activated, -1);

  const XrPointerResult held = Update(ON_SECOND, 1.0f);
  EXPECT_EQ(held.event, XrPointerEvent::NONE);
  EXPECT_EQ(held.pressed, 1);
  EXPECT_EQ(Update(ON_SECOND, 0.5f).activated, -1);

  const XrPointerResult up = Update(ON_SECOND, 0.0f);
  EXPECT_EQ(up.event, XrPointerEvent::ACTIVATE);
  EXPECT_EQ(up.activated, 1);
  EXPECT_EQ(up.pressed, -1);

  EXPECT_EQ(Update(ON_SECOND, 0.0f).activated, -1);
  EXPECT_EQ(Update(ON_SECOND, 0.9f).event, XrPointerEvent::PRESS);
}

TEST_F(TestXrPanelPointer, NothingHappensOnPaddingOrOffThePanel)
{
  EXPECT_EQ(Update(IN_PADDING, 1.0f).event, XrPointerEvent::NONE);
  EXPECT_EQ(Update(IN_PADDING, 0.0f).activated, -1);
  EXPECT_EQ(Update(OFF_PANEL, 1.0f).event, XrPointerEvent::NONE);
  EXPECT_EQ(Update(OFF_PANEL, 0.0f).activated, -1);
}

TEST_F(TestXrPanelPointer, TriggerAlreadyHeldWhenTheRayArrivesDoesNotPress)
{
  EXPECT_EQ(Update(OFF_PANEL, 1.0f).event, XrPointerEvent::NONE);
  EXPECT_EQ(Update(ON_SECOND, 1.0f).event, XrPointerEvent::NONE);
  EXPECT_EQ(Update(ON_SECOND, 0.8f).pressed, -1);
  EXPECT_EQ(Update(ON_SECOND, 0.0f).activated, -1);
}

TEST_F(TestXrPanelPointer, TriggerIsTakenWhileTheRayIsOnThePanelPaddingIncluded)
{
  EXPECT_TRUE(Update(ON_SECOND, 0.0f).suppressTrigger);
  EXPECT_TRUE(Update(IN_PADDING, 0.5f).suppressTrigger);
  EXPECT_FALSE(Update(OFF_PANEL, 0.5f).suppressTrigger);
  EXPECT_FALSE(Update(std::nullopt, 0.5f).suppressTrigger);
}

TEST_F(TestXrPanelPointer, TriggerPressedOnThePanelStaysTakenUntilReleased)
{
  EXPECT_TRUE(Update(ON_SECOND, 1.0f).suppressTrigger);
  EXPECT_TRUE(Update(OFF_PANEL, 1.0f).suppressTrigger);
  EXPECT_TRUE(Update(OFF_PANEL, 0.4f).suppressTrigger);
  EXPECT_FALSE(Update(OFF_PANEL, 0.1f).suppressTrigger);
  EXPECT_FALSE(Update(OFF_PANEL, 1.0f).suppressTrigger);
}

TEST_F(TestXrPanelPointer, TriggerPressedOnPaddingIsTakenButDoesNothing)
{
  EXPECT_TRUE(Update(IN_PADDING, 1.0f).suppressTrigger);
  EXPECT_TRUE(Update(OFF_PANEL, 1.0f).suppressTrigger);
  EXPECT_EQ(Update(OFF_PANEL, 0.0f).activated, -1);
}

TEST_F(TestXrPanelPointer, TriggerPressedElsewhereIsNotTakenAfterLeavingTheRay)
{
  EXPECT_FALSE(Update(OFF_PANEL, 1.0f).suppressTrigger);
  EXPECT_TRUE(Update(ON_FIRST, 1.0f).suppressTrigger);
  EXPECT_FALSE(Update(OFF_PANEL, 1.0f).suppressTrigger);
}

TEST_F(TestXrPanelPointer, HysteresisKeepsATriggerNearTheLevelFromRepeating)
{
  EXPECT_EQ(Update(ON_FIRST, 0.7f).event, XrPointerEvent::PRESS);
  EXPECT_EQ(Update(ON_FIRST, 0.5f).event, XrPointerEvent::NONE);
  EXPECT_EQ(Update(ON_FIRST, 0.7f).event, XrPointerEvent::NONE);
}

TEST_F(TestXrPanelPointer, SmallDriftKeepsThePressOnItsTarget)
{
  Update(ON_FIRST, 0.0f);
  Update(ON_FIRST, 0.9f);

  // 20 below the target's bottom edge, inside the 30 allowed, over the gap and the next target.
  const XrPointerResult drifted = Update(XrVector2f{50.0f, 70.0f}, 0.9f);
  EXPECT_EQ(drifted.pressed, 0);
  EXPECT_EQ(drifted.hover, 0);
  EXPECT_EQ(Update(XrVector2f{50.0f, 70.0f}, 0.0f).activated, 0);
}

TEST_F(TestXrPanelPointer, CursorStaysInsideThePressedTarget)
{
  Update(ON_FIRST, 0.0f);
  Update(ON_FIRST, 0.9f);
  const XrPointerResult drifted = Update(XrVector2f{50.0f, 70.0f}, 0.9f);
  ASSERT_TRUE(drifted.cursor);
  EXPECT_FLOAT_EQ(drifted.cursor->x, 50.0f);
  EXPECT_FLOAT_EQ(drifted.cursor->y, 50.0f);
}

TEST_F(TestXrPanelPointer, DriftingFarCancelsUntilTheTriggerIsReleased)
{
  Update(ON_FIRST, 0.0f);
  Update(ON_FIRST, 0.9f);

  const XrPointerResult far = Update(ON_THIRD, 0.9f);
  EXPECT_EQ(far.event, XrPointerEvent::CANCEL);
  EXPECT_EQ(far.pressed, -1);
  EXPECT_EQ(far.hover, 2);

  // Back on the first target with the trigger still down: nothing presses.
  EXPECT_EQ(Update(ON_FIRST, 0.9f).event, XrPointerEvent::NONE);
  EXPECT_EQ(Update(ON_FIRST, 0.9f).pressed, -1);
  EXPECT_TRUE(Update(ON_FIRST, 0.9f).suppressTrigger);

  const XrPointerResult up = Update(ON_FIRST, 0.0f);
  EXPECT_EQ(up.activated, -1);
  EXPECT_EQ(up.event, XrPointerEvent::NONE);
  EXPECT_EQ(Update(ON_FIRST, 0.9f).event, XrPointerEvent::PRESS);
}

TEST_F(TestXrPanelPointer, LeavingThePlaneCancelsThePress)
{
  Update(ON_FIRST, 0.0f);
  Update(ON_FIRST, 0.9f);
  EXPECT_EQ(Update(std::nullopt, 0.9f).event, XrPointerEvent::CANCEL);
  EXPECT_EQ(Update(ON_FIRST, 0.0f).activated, -1);
}

TEST_F(TestXrPanelPointer, ReleasingAfterDriftingFarOnTheSameFrameCancels)
{
  Update(ON_FIRST, 0.0f);
  Update(ON_FIRST, 0.9f);
  const XrPointerResult up = Update(ON_THIRD, 0.0f);
  EXPECT_EQ(up.event, XrPointerEvent::CANCEL);
  EXPECT_EQ(up.activated, -1);
}

TEST_F(TestXrPanelPointer, PressUsesWhereTheRayWasBeforeTheSqueeze)
{
  Update(ON_FIRST, 0.0f, 0.0);
  Update(ON_FIRST, 0.0f, 0.04);
  // The squeeze moved the aim onto the next target.
  const XrPointerResult down = Update(XrVector2f{50.0f, 70.0f}, 0.9f, 0.06);
  EXPECT_EQ(down.event, XrPointerEvent::PRESS);
  EXPECT_EQ(down.pressed, 0);
}

TEST_F(TestXrPanelPointer, PressIgnoresTheEarlierPositionWhenTheRayMovedFar)
{
  Update(ON_FIRST, 0.0f, 0.0);
  Update(ON_FIRST, 0.0f, 0.04);
  EXPECT_EQ(Update(ON_THIRD, 0.9f, 0.06).pressed, 2);
}

TEST_F(TestXrPanelPointer, PressIgnoresAnEarlierPositionOffThePanel)
{
  Update(OFF_PANEL, 0.0f, 0.0);
  Update(OFF_PANEL, 0.0f, 0.04);
  EXPECT_EQ(Update(ON_SECOND, 0.9f, 0.06).pressed, 1);
}

TEST_F(TestXrPanelPointer, HoverIsKeptJustOutsideItsTarget)
{
  EXPECT_EQ(Update(ON_FIRST, 0.0f).hover, 0);
  EXPECT_EQ(Update(XrVector2f{50.0f, 54.0f}, 0.0f).hover, 0);
  EXPECT_EQ(Update(IN_GAP, 0.0f).hover, 0);
  EXPECT_EQ(Update(XrVector2f{50.0f, 57.0f}, 0.0f).hover, -1);
}

TEST_F(TestXrPanelPointer, HoverMovesToTheNeighborOnceInsideIt)
{
  Update(ON_FIRST, 0.0f);
  EXPECT_EQ(Update(XrVector2f{50.0f, 62.0f}, 0.0f).hover, 1);
}

TEST_F(TestXrPanelPointer, HoverEnterIsReportedOnceAndRateLimited)
{
  EXPECT_EQ(Update(ON_FIRST, 0.0f).event, XrPointerEvent::HOVER_ENTER);
  EXPECT_EQ(Update(ON_FIRST, 0.0f, 0.01).event, XrPointerEvent::NONE);
  EXPECT_EQ(Update(ON_SECOND, 0.0f, 0.01).event, XrPointerEvent::NONE);
  EXPECT_EQ(Update(ON_THIRD, 0.0f, 0.2).event, XrPointerEvent::HOVER_ENTER);
  EXPECT_EQ(Update(IN_PADDING, 0.0f).event, XrPointerEvent::NONE);
}

TEST_F(TestXrPanelPointer, NoHoverEnterWhileTheTriggerIsHeld)
{
  Update(OFF_PANEL, 1.0f);
  EXPECT_EQ(Update(ON_FIRST, 1.0f).event, XrPointerEvent::NONE);
  EXPECT_EQ(Update(ON_SECOND, 1.0f).event, XrPointerEvent::NONE);
}

TEST_F(TestXrPanelPointer, EventsOutrankHoverEnter)
{
  Update(OFF_PANEL, 0.0f);
  // Arrives and presses in one update.
  EXPECT_EQ(Update(ON_FIRST, 0.9f).event, XrPointerEvent::PRESS);
}

TEST_F(TestXrPanelPointer, TargetsThatShrinkDropAStaleTarget)
{
  Update(ON_THIRD, 0.0f);
  Update(ON_THIRD, 0.9f);
  m_targets.resize(1);
  EXPECT_EQ(Update(ON_THIRD, 0.9f).pressed, -1);
  EXPECT_EQ(Update(ON_THIRD, 0.0f).hover, -1);
}

TEST_F(TestXrPanelPointer, ResetForgetsAHeldTrigger)
{
  Update(ON_FIRST, 1.0f);
  m_pointer.Reset();
  EXPECT_FALSE(Update(OFF_PANEL, 0.0f).suppressTrigger);
  EXPECT_EQ(Update(ON_FIRST, 1.0f).event, XrPointerEvent::PRESS);
}

TEST(TestXrPanelPointerHaptics, EveryEventButNoneHasAPulse)
{
  EXPECT_FALSE(HapticForEvent(XrPointerEvent::NONE));
  for (const auto event : {XrPointerEvent::HOVER_ENTER, XrPointerEvent::PRESS,
                           XrPointerEvent::ACTIVATE, XrPointerEvent::CANCEL})
  {
    const auto pulse = HapticForEvent(event);
    ASSERT_TRUE(pulse);
    EXPECT_GT(pulse->amplitude, 0.0f);
    EXPECT_LE(pulse->amplitude, 1.0f);
    EXPECT_GT(pulse->durationNs, 0);
  }
}

TEST(TestXrPanelPointerHaptics, HoverIsTheLightestAndActivateTheStrongest)
{
  const float hover = HapticForEvent(XrPointerEvent::HOVER_ENTER)->amplitude;
  const float press = HapticForEvent(XrPointerEvent::PRESS)->amplitude;
  const float activate = HapticForEvent(XrPointerEvent::ACTIVATE)->amplitude;
  EXPECT_LT(hover, press);
  EXPECT_LT(press, activate);
}

TEST(TestXrPanelPointerHaptics, IntensityScalesAmplitudeAndClampsAtOne)
{
  const float base = HapticForEvent(XrPointerEvent::PRESS)->amplitude;
  EXPECT_FLOAT_EQ(HapticForEvent(XrPointerEvent::PRESS, {0.5f, 1.0f, true})->amplitude,
                  base * 0.5f);
  EXPECT_FLOAT_EQ(HapticForEvent(XrPointerEvent::ACTIVATE, {2.0f, 1.0f, true})->amplitude, 1.0f);
}

TEST(TestXrPanelPointerHaptics, DurationScalesLength)
{
  const int64_t base = HapticForEvent(XrPointerEvent::ACTIVATE)->durationNs;
  EXPECT_EQ(HapticForEvent(XrPointerEvent::ACTIVATE, {1.0f, 2.0f, true})->durationNs, base * 2);
}

TEST(TestXrPanelPointerHaptics, ZeroIntensityIsSilent)
{
  for (const auto event : {XrPointerEvent::HOVER_ENTER, XrPointerEvent::PRESS,
                           XrPointerEvent::ACTIVATE, XrPointerEvent::CANCEL})
    EXPECT_FALSE(HapticForEvent(event, {0.0f, 1.0f, true}));
}

TEST(TestXrPanelPointerHaptics, HoverCanBeTurnedOffAlone)
{
  EXPECT_FALSE(HapticForEvent(XrPointerEvent::HOVER_ENTER, {1.0f, 1.0f, false}));
  EXPECT_TRUE(HapticForEvent(XrPointerEvent::PRESS, {1.0f, 1.0f, false}));
}

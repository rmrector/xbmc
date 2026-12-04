/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/XrPanelInteraction.h"
#include "windowing/openxr/overlays/XrPanelRay.h"

#include <utility>
#include <vector>

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
// A 120x160 pixel panel, 1.2 x 1.6 m, one meter in front of a ray at the origin looking down -z:
// 100 pixels to the meter, the panel's center at pixel (60, 80).
GuiQuad MakeQuad()
{
  GuiQuad quad{};
  quad.pose.orientation.w = 1.0f;
  quad.pose.position = {0.0f, 0.0f, -1.0f};
  quad.size = {1.2f, 1.6f};
  return quad;
}

XrPosef RayAt(float pixelX, float pixelY, float z = 0.0f)
{
  XrPosef pose{};
  pose.orientation.w = 1.0f;
  pose.position = {(pixelX - 60.0f) / 100.0f, (80.0f - pixelY) / 100.0f, z};
  return pose;
}

XrGamepadState Triggers(float left, float right)
{
  XrGamepadState state;
  state.triggers = {left, right};
  return state;
}

class TestXrPanelInteraction : public ::testing::Test
{
protected:
  XrPanelInteractionResult Update(CXrPanelInteraction& interaction,
                                  const std::optional<XrPosef>& pointer,
                                  const XrGamepadState& state)
  {
    m_time += 0.1;
    return interaction.Update(state, pointer, MakeQuad(), {120, 160}, m_targets, m_time,
                              [this](XrHand hand, const XrHapticPulse& pulse)
                              { m_pulses.emplace_back(hand, pulse); });
  }

  double m_time{0.0};
  std::vector<XrRect2Di> m_targets{{{10, 10}, {100, 40}}, {{10, 60}, {100, 40}}};
  std::vector<std::pair<XrHand, XrHapticPulse>> m_pulses;
};
} // namespace

TEST_F(TestXrPanelInteraction, PointingHandsTriggerIsTakenOnlyWhileOnThePanel)
{
  CXrPanelInteraction interaction(XrHand::LEFT);

  const auto on = Update(interaction, RayAt(60, 30), Triggers(0.5f, 0.7f));
  EXPECT_FLOAT_EQ(on.state.triggers[XR_GAMEPAD_LEFT], 0.0f);
  EXPECT_FLOAT_EQ(on.state.triggers[XR_GAMEPAD_RIGHT], 0.7f);

  const auto off = Update(interaction, RayAt(500, 30), Triggers(0.5f, 0.7f));
  EXPECT_FLOAT_EQ(off.state.triggers[XR_GAMEPAD_LEFT], 0.5f);
}

TEST_F(TestXrPanelInteraction, TheOtherHandCanPointAtAPanelToo)
{
  CXrPanelInteraction interaction(XrHand::RIGHT);

  const auto on = Update(interaction, RayAt(60, 30), Triggers(0.5f, 0.7f));
  EXPECT_FLOAT_EQ(on.state.triggers[XR_GAMEPAD_LEFT], 0.5f);
  EXPECT_FLOAT_EQ(on.state.triggers[XR_GAMEPAD_RIGHT], 0.0f);

  Update(interaction, RayAt(60, 30), Triggers(0.0f, 0.9f));
  ASSERT_FALSE(m_pulses.empty());
  EXPECT_EQ(m_pulses.back().first, XrHand::RIGHT);
}

TEST_F(TestXrPanelInteraction, RayHitIsConvertedToPanelPixels)
{
  CXrPanelInteraction interaction(XrHand::LEFT);
  const auto result = Update(interaction, RayAt(60, 80), Triggers(0.0f, 0.0f));
  ASSERT_TRUE(result.pointer.cursor);
  EXPECT_NEAR(result.pointer.cursor->x, 60.0f, 0.01f);
  EXPECT_NEAR(result.pointer.cursor->y, 80.0f, 0.01f);
}

TEST_F(TestXrPanelInteraction, HoverPressAndActivatePulseThePointingHand)
{
  CXrPanelInteraction interaction(XrHand::LEFT);

  Update(interaction, RayAt(60, 30), Triggers(0.0f, 0.0f));
  ASSERT_EQ(m_pulses.size(), 1u);
  EXPECT_EQ(m_pulses[0].first, XrHand::LEFT);
  EXPECT_FLOAT_EQ(m_pulses[0].second.amplitude, HapticForEvent(XrPointerEvent::HOVER_ENTER)->amplitude);

  Update(interaction, RayAt(60, 30), Triggers(0.9f, 0.0f));
  ASSERT_EQ(m_pulses.size(), 2u);
  EXPECT_FLOAT_EQ(m_pulses[1].second.amplitude, HapticForEvent(XrPointerEvent::PRESS)->amplitude);

  const auto up = Update(interaction, RayAt(60, 30), Triggers(0.0f, 0.0f));
  EXPECT_EQ(up.pointer.activated, 0);
  ASSERT_EQ(m_pulses.size(), 3u);
  EXPECT_FLOAT_EQ(m_pulses[2].second.amplitude, HapticForEvent(XrPointerEvent::ACTIVATE)->amplitude);
}

TEST_F(TestXrPanelInteraction, NoSinkIsFine)
{
  CXrPanelInteraction interaction(XrHand::LEFT);
  const auto result = interaction.Update(Triggers(0.0f, 0.0f), RayAt(60, 30), MakeQuad(),
                                         {120, 160}, m_targets, 1.0, {});
  EXPECT_EQ(result.pointer.hover, 0);
}

TEST_F(TestXrPanelInteraction, RayOffTheQuadButInFrontStillMeasuresTheDrift)
{
  CXrPanelInteraction interaction(XrHand::LEFT);
  Update(interaction, RayAt(60, 30), Triggers(0.0f, 0.0f));
  Update(interaction, RayAt(60, 30), Triggers(0.9f, 0.0f));

  const auto far = Update(interaction, RayAt(900, 30), Triggers(0.9f, 0.0f));
  EXPECT_EQ(far.pointer.event, XrPointerEvent::CANCEL);
  EXPECT_TRUE(far.state.triggers[XR_GAMEPAD_LEFT] == 0.0f);
}

TEST_F(TestXrPanelInteraction, RayPointingAwayFromThePanelDoesNothing)
{
  CXrPanelInteraction interaction(XrHand::LEFT);
  const auto result = Update(interaction, RayAt(60, 30, -2.0f), Triggers(0.5f, 0.0f));
  EXPECT_EQ(result.pointer.hover, -1);
  EXPECT_FLOAT_EQ(result.state.triggers[XR_GAMEPAD_LEFT], 0.5f);
}

TEST_F(TestXrPanelInteraction, NoPointerPoseMeansNoHover)
{
  CXrPanelInteraction interaction(XrHand::LEFT);
  const auto result = Update(interaction, std::nullopt, Triggers(0.5f, 0.0f));
  EXPECT_EQ(result.pointer.hover, -1);
  EXPECT_FLOAT_EQ(result.state.triggers[XR_GAMEPAD_LEFT], 0.5f);
}

TEST(TestXrPanelRay, PlaneHitIsNotClippedToTheQuad)
{
  const GuiQuad quad = MakeQuad();
  const auto beside = IntersectQuadPlane(RayAt(500, 30), quad);
  ASSERT_TRUE(beside);
  EXPECT_GT(beside->x, 1.0f);
  EXPECT_FALSE(IntersectQuad(RayAt(500, 30), quad));

  const auto inside = IntersectQuad(RayAt(60, 80), quad);
  ASSERT_TRUE(inside);
  EXPECT_NEAR(inside->x, 0.5f, 1e-4f);
  EXPECT_NEAR(inside->y, 0.5f, 1e-4f);
}

TEST(TestXrPanelRay, NoHitFromBehindOrWithAnEmptyQuad)
{
  GuiQuad quad = MakeQuad();
  EXPECT_FALSE(IntersectQuadPlane(RayAt(60, 80, -2.0f), quad));
  quad.size = {0.0f, 1.0f};
  EXPECT_FALSE(IntersectQuadPlane(RayAt(60, 80), quad));
}

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/XrPanelVisibility.h"

#include <cmath>

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
XrQuaternionf AboutY(float degrees)
{
  const float half = degrees * 0.01745329252f * 0.5f;
  return {0.0f, std::sin(half), 0.0f, std::cos(half)};
}

//! A panel \p distance ahead, \p gazeDegrees to the right of the view's center and turned
//! \p turnDegrees away from facing the viewer.
XrPosef Panel(float gazeDegrees, float turnDegrees, float distance = 0.5f)
{
  const float gaze = gazeDegrees * 0.01745329252f;
  XrPosef pose;
  pose.position = {distance * std::sin(gaze), 0.0f, -distance * std::cos(gaze)};
  pose.orientation = AboutY(turnDegrees);
  return pose;
}
} // namespace

TEST(TestXrPanelVisibility, FacingAndCenteredIsFullyVisible)
{
  EXPECT_FLOAT_EQ(ComputePanelOpacity(Panel(0.0f, 0.0f)), 1.0f);
}

TEST(TestXrPanelVisibility, BackToTheViewerIsHidden)
{
  EXPECT_FLOAT_EQ(ComputePanelOpacity(Panel(0.0f, 180.0f)), 0.0f);
}

TEST(TestXrPanelVisibility, CenteredPanelsShowAtMoreOfAnAngleThanThoseAtTheEdge)
{
  EXPECT_FLOAT_EQ(ComputePanelOpacity(Panel(0.0f, 55.0f)), 1.0f);
  EXPECT_FLOAT_EQ(ComputePanelOpacity(Panel(60.0f, 55.0f)), 0.0f);
}

TEST(TestXrPanelVisibility, FadesBetweenVisibleAndHidden)
{
  const float partial = ComputePanelOpacity(Panel(0.0f, 68.0f));
  EXPECT_GT(partial, 0.0f);
  EXPECT_LT(partial, 1.0f);
  EXPECT_GT(ComputePanelOpacity(Panel(0.0f, 62.0f)), ComputePanelOpacity(Panel(0.0f, 72.0f)));
}

TEST(TestXrPanelVisibility, TurnScaleWidensOrNarrowsTheAllowedAngle)
{
  EXPECT_FLOAT_EQ(ComputePanelOpacity(Panel(0.0f, 80.0f), 1.0f), 0.0f);
  EXPECT_FLOAT_EQ(ComputePanelOpacity(Panel(0.0f, 80.0f), 1.3f), 1.0f);
  EXPECT_FLOAT_EQ(ComputePanelOpacity(Panel(0.0f, 55.0f), 0.5f), 0.0f);
}

TEST(TestXrPanelVisibility, BehindTheViewerIsHiddenWhateverItsTurn)
{
  XrPosef pose;
  pose.position = {0.0f, 0.0f, 0.5f};
  pose.orientation = {0.0f, 1.0f, 0.0f, 0.0f};
  EXPECT_FLOAT_EQ(ComputePanelOpacity(pose), 0.0f);
}

TEST(TestXrPanelVisibility, ComposingWithTheIdentityChangesNothing)
{
  const XrPosef identity{{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f}};
  const XrPosef pose = Panel(20.0f, 30.0f);
  const XrPosef composed = ComposePoses(identity, pose);
  EXPECT_NEAR(composed.position.x, pose.position.x, 1e-6f);
  EXPECT_NEAR(composed.position.z, pose.position.z, 1e-6f);
  EXPECT_NEAR(composed.orientation.y, pose.orientation.y, 1e-6f);
}

TEST(TestXrPanelVisibility, ComposingRotatesTheChildsPosition)
{
  const XrPosef parent{AboutY(90.0f), {1.0f, 0.0f, 0.0f}};
  const XrPosef child{{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, -1.0f}};
  // A quarter turn about +y takes -z to -x.
  const XrPosef composed = ComposePoses(parent, child);
  EXPECT_NEAR(composed.position.x, 0.0f, 1e-5f);
  EXPECT_NEAR(composed.position.z, 0.0f, 1e-5f);
}

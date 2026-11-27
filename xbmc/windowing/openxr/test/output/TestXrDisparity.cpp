/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrDisparity.h"

#include <cmath>

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
// 3.2 m over 1920 px, half IPD 32 mm.
constexpr DisparityParams PARAMS{0.032f, 3.2f, 1920, 0.3f};
constexpr float METERS_PER_PIXEL = 3.2f / 1920.0f;
} // namespace

TEST(TestXrDisparity, ZeroDepthDoesNotShift)
{
  EXPECT_FLOAT_EQ(ComputeGuiShiftPixels(0.0f, PARAMS), 0.0f);
}

TEST(TestXrDisparity, PositiveDepthShiftsRight)
{
  // 1 / (1 - 0.3) - 1 = 3/7 of the half IPD.
  const float expected = 0.032f * (3.0f / 7.0f) / METERS_PER_PIXEL;
  EXPECT_NEAR(ComputeGuiShiftPixels(1.0f, PARAMS), expected, 1e-3f);
  EXPECT_GT(ComputeGuiShiftPixels(1.0f, PARAMS), 0.0f);
}

TEST(TestXrDisparity, NegativeDepthShiftsLeft)
{
  // 1 / (1 + 0.3) - 1 = -3/13 of the half IPD.
  const float expected = 0.032f * (-3.0f / 13.0f) / METERS_PER_PIXEL;
  EXPECT_NEAR(ComputeGuiShiftPixels(-1.0f, PARAMS), expected, 1e-3f);
}

TEST(TestXrDisparity, LargeDepthIsClamped)
{
  const float limit = ComputeGuiShiftPixels(MAX_DEPTH_FACTOR / PARAMS.comfort, PARAMS);
  EXPECT_FLOAT_EQ(ComputeGuiShiftPixels(100.0f, PARAMS), limit);
  EXPECT_TRUE(std::isfinite(limit));
}

TEST(TestXrDisparity, LargeNegativeDepthStaysBounded)
{
  // The shift approaches, and never exceeds, one half IPD towards the far side.
  EXPECT_GT(ComputeGuiShiftPixels(-1000.0f, PARAMS), -0.032f / METERS_PER_PIXEL);
}

TEST(TestXrDisparity, ShiftScalesWithIpdAndResolution)
{
  DisparityParams wide = PARAMS;
  wide.halfIpd *= 2.0f;
  EXPECT_NEAR(ComputeGuiShiftPixels(1.0f, wide), 2.0f * ComputeGuiShiftPixels(1.0f, PARAMS), 1e-3f);

  DisparityParams hires = PARAMS;
  hires.guiWidth *= 2;
  EXPECT_NEAR(ComputeGuiShiftPixels(1.0f, hires), 2.0f * ComputeGuiShiftPixels(1.0f, PARAMS),
              1e-3f);
}

TEST(TestXrDisparity, InvalidGeometryDoesNotShift)
{
  DisparityParams bad = PARAMS;
  bad.guiWidth = 0;
  EXPECT_FLOAT_EQ(ComputeGuiShiftPixels(1.0f, bad), 0.0f);
  bad = PARAMS;
  bad.quadWidth = 0.0f;
  EXPECT_FLOAT_EQ(ComputeGuiShiftPixels(1.0f, bad), 0.0f);
}

TEST(TestXrDisparity, HalfIpdIsHalfTheEyeDistance)
{
  std::array<XrView, 2> views{};
  views[0].pose.position = {-0.032f, 0.0f, 0.0f};
  views[1].pose.position = {0.032f, 0.0f, 0.0f};
  EXPECT_NEAR(ComputeHalfIpd(views), 0.032f, 1e-6f);

  views[1].pose.position = views[0].pose.position;
  EXPECT_FLOAT_EQ(ComputeHalfIpd(views), 0.0f);
}

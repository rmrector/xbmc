/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrSpaceMetrics.h"

#include <cmath>

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

TEST(TestXrSpaceMetrics, TrackingFromFlags)
{
  constexpr XrSpaceLocationFlags VALID = XR_SPACE_LOCATION_POSITION_VALID_BIT;
  constexpr XrSpaceLocationFlags TRACKED = XR_SPACE_LOCATION_POSITION_TRACKED_BIT;

  EXPECT_EQ(ClassifyTracking(0, VALID, TRACKED), XrTracking::NONE);
  EXPECT_EQ(ClassifyTracking(VALID, VALID, TRACKED), XrTracking::ESTIMATED);
  EXPECT_EQ(ClassifyTracking(VALID | TRACKED, VALID, TRACKED), XrTracking::TRACKED);
  EXPECT_EQ(ClassifyTracking(TRACKED, VALID, TRACKED), XrTracking::TRACKED);
}

TEST(TestXrSpaceMetrics, StageBoundsFromResult)
{
  const XrExtent2Df extent{2.4f, 2.0f};

  const XrStageInfo available = ClassifyStageBounds(XR_SUCCESS, extent);
  EXPECT_EQ(available.bounds, XrStageBounds::AVAILABLE);
  EXPECT_FLOAT_EQ(available.size.width, 2.4f);
  EXPECT_FLOAT_EQ(available.size.height, 2.0f);

  EXPECT_EQ(ClassifyStageBounds(XR_SPACE_BOUNDS_UNAVAILABLE, extent).bounds,
            XrStageBounds::UNAVAILABLE);
  EXPECT_EQ(ClassifyStageBounds(XR_ERROR_REFERENCE_SPACE_UNSUPPORTED, extent).bounds,
            XrStageBounds::UNKNOWN);
}

TEST(TestXrSpaceMetrics, YawOfIdentityIsZero)
{
  EXPECT_NEAR(ComputeYawDegrees({0.0f, 0.0f, 0.0f, 1.0f}), 0.0f, 1e-4f);
}

TEST(TestXrSpaceMetrics, YawIsPositiveTowardsTheLeft)
{
  const float half = std::sqrt(0.5f);
  EXPECT_NEAR(ComputeYawDegrees({0.0f, half, 0.0f, half}), 90.0f, 1e-3f);
  EXPECT_NEAR(ComputeYawDegrees({0.0f, -half, 0.0f, half}), -90.0f, 1e-3f);
}

TEST(TestXrSpaceMetrics, ScreenAngle)
{
  EXPECT_NEAR(ComputeScreenAngleDegrees(2.0f, 1.0f), 90.0f, 1e-3f);
  EXPECT_FLOAT_EQ(ComputeScreenAngleDegrees(2.0f, 0.0f), 0.0f);
  EXPECT_FLOAT_EQ(ComputeScreenAngleDegrees(0.0f, 1.0f), 0.0f);
}

TEST(TestXrSpaceMetrics, QuadPixelsPerDegree)
{
  // 3600 pixels over 2 m seen from 2 m: 1 degree spans about 3.49 cm, 62.8 pixels.
  EXPECT_NEAR(ComputeQuadPixelsPerDegree(3600, 2.0f, 2.0f), 62.832f, 1e-2f);
  EXPECT_FLOAT_EQ(ComputeQuadPixelsPerDegree(0, 2.0f, 2.0f), 0.0f);
  EXPECT_FLOAT_EQ(ComputeQuadPixelsPerDegree(3600, 0.0f, 2.0f), 0.0f);
  EXPECT_FLOAT_EQ(ComputeQuadPixelsPerDegree(3600, 2.0f, 0.0f), 0.0f);
}

TEST(TestXrSpaceMetrics, ViewPixelsPerDegree)
{
  const float quarter = std::atan(1.0f);
  const XrFovf fov{-quarter, quarter, quarter, -quarter};
  // The tangent span is 2, so 1000 pixels give 500 per radian.
  EXPECT_NEAR(ComputeViewPixelsPerDegree(1000, fov), 8.727f, 1e-3f);
  EXPECT_FLOAT_EQ(ComputeViewPixelsPerDegree(0, fov), 0.0f);
  EXPECT_FLOAT_EQ(ComputeViewPixelsPerDegree(1000, XrFovf{}), 0.0f);
}

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/stats/XrStatsPlacement.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
XrOverlayContext MakeContext()
{
  XrOverlayContext context;
  context.imageRect = ComputeOverlayImageRect({960, 324}, 1080, false);
  return context;
}

XrVector3f Rotate(const XrQuaternionf& q, const XrVector3f& v)
{
  // v' = v + 2w(u x v) + 2u x (u x v), u = (x, y, z)
  const XrVector3f cross{q.y * v.z - q.z * v.y, q.z * v.x - q.x * v.z, q.x * v.y - q.y * v.x};
  const XrVector3f cross2{q.y * cross.z - q.z * cross.y, q.z * cross.x - q.x * cross.z,
                          q.x * cross.y - q.y * cross.x};
  return {v.x + 2.0f * (q.w * cross.x + cross2.x), v.y + 2.0f * (q.w * cross.y + cross2.y),
          v.z + 2.0f * (q.w * cross.z + cross2.z)};
}
} // namespace

TEST(TestXrStatsPlacement, IsAttachedToTheLeftController)
{
  EXPECT_EQ(PlaceStatsPanel(MakeContext()).space, XrOverlaySpace::LEFT_CONTROLLER);
}

TEST(TestXrStatsPlacement, FacesPlusZWithTheTextTopTowardsPlusY)
{
  const XrQuaternionf q = PlaceStatsPanel(MakeContext()).quad.pose.orientation;
  const XrVector3f normal = Rotate(q, {0.0f, 0.0f, 1.0f});
  const XrVector3f top = Rotate(q, {0.0f, 1.0f, 0.0f});

  EXPECT_NEAR(normal.z, 1.0f, 1e-5f);
  EXPECT_NEAR(top.y, 1.0f, 1e-5f);
}

TEST(TestXrStatsPlacement, SitsBehindTheGrip)
{
  EXPECT_GT(PlaceStatsPanel(MakeContext()).quad.pose.position.z, 0.0f);
}

TEST(TestXrStatsPlacement, IsAttachedWhereThePlacementSays)
{
  XrOverlayContext context = MakeContext();
  context.placement.statsMount = {XrHand::RIGHT, XrPanelPose::BOOK};
  EXPECT_EQ(PlaceStatsPanel(context).space, XrOverlaySpace::RIGHT_CONTROLLER);
}

TEST(TestXrStatsPlacement, WidthSettingSizesTheQuadAndHeightFollowsTheImageRect)
{
  XrOverlayContext narrow = MakeContext();
  XrOverlayContext wide = MakeContext();
  wide.placement.statsWidth = narrow.placement.statsWidth * 2.0f;

  const XrOverlayPlacement a = PlaceStatsPanel(narrow);
  const XrOverlayPlacement b = PlaceStatsPanel(wide);
  EXPECT_FLOAT_EQ(a.quad.size.width, narrow.placement.statsWidth);
  EXPECT_FLOAT_EQ(b.quad.size.width, a.quad.size.width * 2.0f);
  EXPECT_NEAR(a.quad.size.height, a.quad.size.width * 324.0f / 960.0f, 1e-6f);
}

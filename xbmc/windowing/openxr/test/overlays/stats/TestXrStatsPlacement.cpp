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
XrOverlayContext MakeContext(bool hasFloorSpace, bool bottomLeft)
{
  XrOverlayContext context;
  context.imageWidth = 1920;
  context.imageHeight = 1080;
  context.hasFloorSpace = hasFloorSpace;
  context.imageOriginBottomLeft = bottomLeft;
  return context;
}
} // namespace

TEST(TestXrStatsPlacement, ShowsOnlyTheTextStrip)
{
  const XrOverlayContext context = MakeContext(true, false);
  const XrOverlayPlacement placed = PlaceStatsPanel(context);
  const XrRect2Di strip = ComputeStatsImageRect(1920, 1080, false);

  EXPECT_EQ(placed.imageRect.offset.x, strip.offset.x);
  EXPECT_EQ(placed.imageRect.offset.y, strip.offset.y);
  EXPECT_EQ(placed.imageRect.extent.width, strip.extent.width);
  EXPECT_EQ(placed.imageRect.extent.height, strip.extent.height);
}

TEST(TestXrStatsPlacement, StripFollowsImageOrigin)
{
  const XrOverlayPlacement top = PlaceStatsPanel(MakeContext(true, false));
  const XrOverlayPlacement bottom = PlaceStatsPanel(MakeContext(true, true));

  EXPECT_EQ(top.imageRect.extent.height, bottom.imageRect.extent.height);
  EXPECT_NE(top.imageRect.offset.y, bottom.imageRect.offset.y);
}

TEST(TestXrStatsPlacement, UsesTheFloorSpaceWhenThereIsOne)
{
  const XrOverlayContext context = MakeContext(true, false);
  const XrOverlayPlacement placed = PlaceStatsPanel(context);
  const XrPlacement& p = context.placement;
  const GuiQuad expected =
      ComputeFloorQuad(p.screenDistance, p.statsDistance, p.statsWidth, p.statsTilt, 0.0f,
                       placed.imageRect.extent.width, placed.imageRect.extent.height);

  EXPECT_EQ(placed.space, XrOverlaySpace::FLOOR);
  EXPECT_FLOAT_EQ(placed.quad.pose.position.y, expected.pose.position.y);
  EXPECT_FLOAT_EQ(placed.quad.size.width, expected.size.width);
  EXPECT_FLOAT_EQ(placed.quad.size.height, expected.size.height);
}

TEST(TestXrStatsPlacement, AssumesAStandingEyeHeightWithoutAFloorSpace)
{
  const XrOverlayContext context = MakeContext(false, false);
  const XrOverlayPlacement placed = PlaceStatsPanel(context);
  const XrPlacement& p = context.placement;
  const GuiQuad expected =
      ComputeFloorQuad(p.screenDistance, p.statsDistance, p.statsWidth, p.statsTilt, -1.6f,
                       placed.imageRect.extent.width, placed.imageRect.extent.height);

  EXPECT_FLOAT_EQ(placed.quad.pose.position.y, expected.pose.position.y);
  EXPECT_LT(placed.quad.pose.position.y, 0.0f);
}

TEST(TestXrStatsPlacement, PlacementSettingsMoveTheQuad)
{
  XrOverlayContext narrow = MakeContext(true, false);
  XrOverlayContext wide = MakeContext(true, false);
  wide.placement.statsWidth = narrow.placement.statsWidth * 2.0f;

  EXPECT_FLOAT_EQ(PlaceStatsPanel(wide).quad.size.width,
                  PlaceStatsPanel(narrow).quad.size.width * 2.0f);
}

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrQuadLayout.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
constexpr LayerOffsets OFFSETS{0.1f, 0.25f};
}

TEST(TestXrQuadLayout, PlacedAheadFacingOrigin)
{
  const GuiQuad quad = ComputeGuiQuad(2.0f, 3.2f, 1920, 1080);

  EXPECT_FLOAT_EQ(quad.pose.position.x, 0.0f);
  EXPECT_FLOAT_EQ(quad.pose.position.y, 0.0f);
  EXPECT_FLOAT_EQ(quad.pose.position.z, -2.0f);
  EXPECT_FLOAT_EQ(quad.pose.orientation.w, 1.0f);
  EXPECT_FLOAT_EQ(quad.pose.orientation.x, 0.0f);
}

TEST(TestXrQuadLayout, HeightFollowsGuiAspect)
{
  const GuiQuad wide = ComputeGuiQuad(2.0f, 3.2f, 1920, 1080);
  EXPECT_FLOAT_EQ(wide.size.width, 3.2f);
  EXPECT_FLOAT_EQ(wide.size.height, 1.8f);

  const GuiQuad square = ComputeGuiQuad(2.0f, 2.0f, 1000, 1000);
  EXPECT_FLOAT_EQ(square.size.height, 2.0f);
}

TEST(TestXrQuadLayout, VideoLayerIsAtTheGivenDistance)
{
  const GuiQuad video = ComputeLayerQuad(XrLayerKind::VIDEO, 2.0f, 3.2f, OFFSETS, 1920, 1080);
  const GuiQuad plain = ComputeGuiQuad(2.0f, 3.2f, 1920, 1080);

  EXPECT_FLOAT_EQ(video.pose.position.z, plain.pose.position.z);
  EXPECT_FLOAT_EQ(video.size.width, plain.size.width);
}

TEST(TestXrQuadLayout, NearerLayersAreCloserByTheirOwnOffset)
{
  const GuiQuad subs = ComputeLayerQuad(XrLayerKind::SUBTITLES, 2.0f, 3.2f, OFFSETS, 1920, 1080);
  const GuiQuad gui = ComputeLayerQuad(XrLayerKind::GUI, 2.0f, 3.2f, OFFSETS, 1920, 1080);

  EXPECT_FLOAT_EQ(subs.pose.position.z, -1.9f);
  EXPECT_FLOAT_EQ(gui.pose.position.z, -1.75f);
}

TEST(TestXrQuadLayout, AllLayersHaveTheSameSize)
{
  const GuiQuad video = ComputeLayerQuad(XrLayerKind::VIDEO, 2.0f, 3.2f, OFFSETS, 1920, 1080);
  const GuiQuad gui = ComputeLayerQuad(XrLayerKind::GUI, 2.0f, 3.2f, OFFSETS, 1920, 1080);

  EXPECT_FLOAT_EQ(gui.size.width, video.size.width);
  EXPECT_FLOAT_EQ(gui.size.height, video.size.height);
}

TEST(TestXrQuadLayout, SharedImageIsShownToBothEyes)
{
  const EyeQuads quads = ChooseEyeQuads(false, {true, false});

  ASSERT_EQ(quads.count, 1);
  EXPECT_EQ(quads.quads[0].image, 0);
  EXPECT_EQ(quads.quads[0].visibility, XR_EYE_VISIBILITY_BOTH);
}

TEST(TestXrQuadLayout, PerEyeImagesAreShownToTheirEye)
{
  const EyeQuads quads = ChooseEyeQuads(true, {true, true});

  ASSERT_EQ(quads.count, 2);
  EXPECT_EQ(quads.quads[0].image, 0);
  EXPECT_EQ(quads.quads[0].visibility, XR_EYE_VISIBILITY_LEFT);
  EXPECT_EQ(quads.quads[1].image, 1);
  EXPECT_EQ(quads.quads[1].visibility, XR_EYE_VISIBILITY_RIGHT);
}

TEST(TestXrQuadLayout, PerEyeLayerNeedsBothImages)
{
  EXPECT_EQ(ChooseEyeQuads(true, {true, false}).count, 0);
  EXPECT_EQ(ChooseEyeQuads(true, {false, true}).count, 0);
}

TEST(TestXrQuadLayout, SharedLayerNeedsTheLeftImage)
{
  EXPECT_EQ(ChooseEyeQuads(false, {false, true}).count, 0);
  EXPECT_EQ(ChooseEyeQuads(false, {false, false}).count, 0);
}

TEST(TestXrQuadLayout, ZeroGuiWidthGivesEmptyHeight)
{
  EXPECT_FLOAT_EQ(ComputeGuiQuad(2.0f, 3.0f, 0, 1080).size.height, 0.0f);
}


namespace
{
constexpr int GUI_W = 1920;
constexpr int GUI_H = 1080;

// Direction of the quad's top edge: the local +y axis turned about x.
XrVector3f TopEdge(const XrQuaternionf& q)
{
  return {0.0f, 1.0f - 2.0f * q.x * q.x, 2.0f * q.x * q.w};
}

XrVector3f Normal(const XrQuaternionf& q)
{
  return {0.0f, -2.0f * q.x * q.w, 1.0f - 2.0f * q.x * q.x};
}
} // namespace

TEST(TestXrQuadLayout, FloorQuadLiesFlatWithItsNormalUp)
{
  const GuiQuad quad = ComputeFloorQuad(2.0f, 1.0f, 2.0f, 0.0f, -1.6f, GUI_W, GUI_H);
  const XrVector3f normal = Normal(quad.pose.orientation);

  EXPECT_NEAR(normal.y, 1.0f, 1e-5f);
  EXPECT_NEAR(normal.z, 0.0f, 1e-5f);
  EXPECT_FLOAT_EQ(quad.pose.orientation.y, 0.0f);
  EXPECT_FLOAT_EQ(quad.pose.orientation.z, 0.0f);
}

TEST(TestXrQuadLayout, FloorQuadTopEdgePointsAwayFromTheViewer)
{
  const GuiQuad quad = ComputeFloorQuad(2.0f, 1.0f, 2.0f, 0.0f, -1.6f, GUI_W, GUI_H);

  EXPECT_NEAR(TopEdge(quad.pose.orientation).z, -1.0f, 1e-5f);
}

TEST(TestXrQuadLayout, FloorQuadNearEdgeIsTowardTheOriginFromTheScreen)
{
  const GuiQuad quad = ComputeFloorQuad(2.0f, 1.0f, 2.0f, 0.0f, -1.6f, GUI_W, GUI_H);

  EXPECT_FLOAT_EQ(quad.size.width, 2.0f);
  EXPECT_FLOAT_EQ(quad.size.height, 2.0f * 1080.0f / 1920.0f);
  EXPECT_NEAR(quad.pose.position.y, -1.6f, 1e-5f);
  EXPECT_NEAR(quad.pose.position.z + quad.size.height / 2.0f, -1.0f, 1e-5f);
  EXPECT_FLOAT_EQ(quad.pose.position.x, 0.0f);
}

TEST(TestXrQuadLayout, FloorQuadZeroDistanceStartsAtTheScreenPlane)
{
  const GuiQuad quad = ComputeFloorQuad(2.5f, 0.0f, 2.0f, 0.0f, 0.0f, GUI_W, GUI_H);

  EXPECT_NEAR(quad.pose.position.z + quad.size.height / 2.0f, -2.5f, 1e-5f);
}

TEST(TestXrQuadLayout, FloorQuadBottomEdgeStaysOnTheFloorWhenTilted)
{
  const GuiQuad quad = ComputeFloorQuad(2.0f, 1.0f, 2.0f, 30.0f, -1.6f, GUI_W, GUI_H);
  const XrVector3f top = TopEdge(quad.pose.orientation);
  const float half = quad.size.height / 2.0f;

  EXPECT_NEAR(quad.pose.position.y - half * top.y, -1.6f, 1e-5f);
  EXPECT_NEAR(quad.pose.position.z - half * top.z, -1.0f, 1e-5f);
}

TEST(TestXrQuadLayout, FloorQuadTiltedFullyStandsUpFacingTheOrigin)
{
  const GuiQuad quad = ComputeFloorQuad(2.0f, 1.0f, 2.0f, 90.0f, 0.0f, GUI_W, GUI_H);
  const XrVector3f normal = Normal(quad.pose.orientation);

  EXPECT_NEAR(normal.y, 0.0f, 1e-5f);
  EXPECT_NEAR(normal.z, 1.0f, 1e-5f);
  EXPECT_NEAR(quad.pose.position.y, quad.size.height / 2.0f, 1e-5f);
  EXPECT_NEAR(quad.pose.position.z, -1.0f, 1e-5f);
}

TEST(TestXrQuadLayout, StatsImageRectIsTheTopStrip)
{
  const XrRect2Di rect = ComputeStatsImageRect(GUI_W, GUI_H, false);

  EXPECT_EQ(rect.offset.x, 0);
  EXPECT_EQ(rect.extent.width, GUI_W);
  EXPECT_GT(rect.extent.height, 0);
  EXPECT_LT(rect.extent.height, GUI_H / 2);
  EXPECT_EQ(rect.offset.y, 0);
}

TEST(TestXrQuadLayout, StatsImageRectIsAtTheHighRowsWhenRowsCountFromTheBottom)
{
  const XrRect2Di rect = ComputeStatsImageRect(GUI_W, GUI_H, true);

  EXPECT_EQ(rect.offset.y + rect.extent.height, GUI_H);
  EXPECT_EQ(rect.extent.height, ComputeStatsImageRect(GUI_W, GUI_H, false).extent.height);
}

TEST(TestXrQuadLayout, FloorQuadHeightFollowsTheStatsStrip)
{
  const XrRect2Di rect = ComputeStatsImageRect(GUI_W, GUI_H, false);
  const GuiQuad quad =
      ComputeFloorQuad(2.0f, 1.0f, 2.0f, 0.0f, 0.0f, rect.extent.width, rect.extent.height);

  EXPECT_NEAR(quad.size.height, 2.0f * rect.extent.height / rect.extent.width, 1e-5f);
}

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/XrQuadLayout.h"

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

TEST(TestXrQuadLayout, DebugQuadLeftEdgeStaysBesideTheScreen)
{
  const GuiQuad quad = ComputeDebugQuad(2.0f, 3.2f, 0.5f, 0.1f, 0.0f, 1920, 1080);
  EXPECT_FLOAT_EQ(quad.size.width, 1.6f);

  // The quad's local x axis rotated by the orientation points along its width.
  const XrQuaternionf& q = quad.pose.orientation;
  const float axisX = 1.0f - 2.0f * q.y * q.y;
  const float axisZ = -2.0f * q.y * q.w;

  EXPECT_NEAR(quad.pose.position.x - axisX * quad.size.width / 2.0f, 1.6f + 0.1f, 1e-4f);
  EXPECT_NEAR(quad.pose.position.z - axisZ * quad.size.width / 2.0f, -2.0f, 1e-4f);
}

TEST(TestXrQuadLayout, DebugQuadNeverGoesBehindTheScreenPlane)
{
  const GuiQuad quad = ComputeDebugQuad(2.0f, 3.2f, 0.5f, 0.1f, 0.0f, 1920, 1080);
  const XrQuaternionf& q = quad.pose.orientation;
  const float axisZ = -2.0f * q.y * q.w;

  // The right edge is nearer to the viewer than the left edge.
  EXPECT_GT(quad.pose.position.z + axisZ * quad.size.width / 2.0f,
            quad.pose.position.z - axisZ * quad.size.width / 2.0f);
}

TEST(TestXrQuadLayout, DebugQuadTopIsLevelWithTheScreenTop)
{
  const GuiQuad screen = ComputeGuiQuad(2.0f, 3.2f, 1920, 1080);
  const GuiQuad quad = ComputeDebugQuad(2.0f, 3.2f, 0.5f, 0.1f, 0.0f, 1920, 1080);

  EXPECT_FLOAT_EQ(quad.pose.position.y + quad.size.height / 2.0f, screen.size.height / 2.0f);
}

TEST(TestXrQuadLayout, DebugQuadVerticalPositionSpansTheScreenHeight)
{
  const GuiQuad screen = ComputeGuiQuad(2.0f, 3.2f, 1920, 1080);
  const GuiQuad centered = ComputeDebugQuad(2.0f, 3.2f, 0.5f, 0.1f, 0.5f, 1920, 1080);
  const GuiQuad bottom = ComputeDebugQuad(2.0f, 3.2f, 0.5f, 0.1f, 1.0f, 1920, 1080);

  EXPECT_FLOAT_EQ(centered.pose.position.y, 0.0f);
  EXPECT_FLOAT_EQ(bottom.pose.position.y - bottom.size.height / 2.0f, -screen.size.height / 2.0f);
}

TEST(TestXrQuadLayout, DebugQuadTurnsTowardTheViewer)
{
  const GuiQuad quad = ComputeDebugQuad(2.0f, 3.2f, 0.5f, 0.1f, 0.0f, 1920, 1080);

  // The normal is the quad's local +z axis rotated by the orientation.
  const XrQuaternionf& q = quad.pose.orientation;
  const float normalX = 2.0f * q.y * q.w;
  const float normalZ = 1.0f - 2.0f * q.y * q.y;

  EXPECT_LT(normalX, 0.0f);
  EXPECT_GT(normalZ, 0.0f);
  // Faces the origin as seen from the quad's unrotated centre: 1.6 + 0.1 + 0.8 to the right.
  EXPECT_NEAR(normalX / normalZ, -(1.6f + 0.1f + 0.8f) / 2.0f, 1e-4f);
  EXPECT_FLOAT_EQ(q.x, 0.0f);
  EXPECT_FLOAT_EQ(q.z, 0.0f);
}

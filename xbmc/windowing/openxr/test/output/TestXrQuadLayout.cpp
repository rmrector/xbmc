/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrQuadLayout.h"

#include <cmath>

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

TEST(TestXrQuadLayout, PitchOrbitsUpAndTurnsToFaceOrigin)
{
  const GuiQuad quad = ComputeGuiQuad(2.0f, 3.2f, 1920, 1080);
  const XrPosef up = PitchAboutOrigin(quad.pose, 30.0f);

  EXPECT_NEAR(up.position.x, 0.0f, 1e-5f);
  EXPECT_NEAR(up.position.y, 2.0f * std::sin(M_PI / 6.0), 1e-5f);
  EXPECT_NEAR(up.position.z, -2.0f * std::cos(M_PI / 6.0), 1e-5f);
  EXPECT_NEAR(up.orientation.x, std::sin(M_PI / 12.0), 1e-5f);
  EXPECT_NEAR(up.orientation.w, std::cos(M_PI / 12.0), 1e-5f);

  const XrPosef down = PitchAboutOrigin(quad.pose, -30.0f);
  EXPECT_NEAR(down.position.y, -up.position.y, 1e-5f);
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

TEST(TestXrQuadLayout, SharedImageCanBeSplitIntoTwoQuads)
{
  const EyeQuads quads = ChooseEyeQuads(false, {true, false}, true);

  ASSERT_EQ(quads.count, 2);
  EXPECT_EQ(quads.quads[0].image, 0);
  EXPECT_EQ(quads.quads[0].visibility, XR_EYE_VISIBILITY_LEFT);
  EXPECT_EQ(quads.quads[1].image, 0);
  EXPECT_EQ(quads.quads[1].visibility, XR_EYE_VISIBILITY_RIGHT);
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


TEST(TestXrQuadLayout, OverlayImageRectIsTheDeclaredSizeAtTheTopLeft)
{
  const XrRect2Di rect = ComputeOverlayImageRect({960, 324}, 1080, false);

  EXPECT_EQ(rect.offset.x, 0);
  EXPECT_EQ(rect.offset.y, 0);
  EXPECT_EQ(rect.extent.width, 960);
  EXPECT_EQ(rect.extent.height, 324);
}

TEST(TestXrQuadLayout, OverlayImageRectIsAtTheHighRowsWhenRowsCountFromTheBottom)
{
  const XrRect2Di rect = ComputeOverlayImageRect({960, 324}, 1080, true);

  EXPECT_EQ(rect.offset.y + rect.extent.height, 1080);
  EXPECT_EQ(rect.extent.width, 960);
  EXPECT_EQ(rect.extent.height, 324);
}

TEST(TestXrQuadLayout, FlatScreenHasNoCylinder)
{
  EXPECT_FALSE(ComputeLayerCylinder(XrLayerKind::VIDEO, 2.5f, 3.2f, {0.1f, 0.2f}, 1920, 1080, 0.0f));
}

TEST(TestXrQuadLayout, FullCurvatureCentersTheCylinderOnTheViewer)
{
  const auto cylinder =
      ComputeLayerCylinder(XrLayerKind::VIDEO, 2.5f, 3.2f, {0.1f, 0.2f}, 1920, 1080, 1.0f);
  ASSERT_TRUE(cylinder);
  EXPECT_FLOAT_EQ(cylinder->pose.position.z, 0.0f);
  EXPECT_FLOAT_EQ(cylinder->radius, 2.5f);
  EXPECT_NEAR(cylinder->centralAngle * cylinder->radius, 3.2f, 1e-5f);
  EXPECT_NEAR(cylinder->aspectRatio, 16.0f / 9.0f, 1e-5f);
}

TEST(TestXrQuadLayout, PartialCurvatureMovesTheCenterBehindTheViewer)
{
  const auto cylinder =
      ComputeLayerCylinder(XrLayerKind::VIDEO, 2.0f, 3.2f, {0.1f, 0.2f}, 1920, 1080, 0.5f);
  ASSERT_TRUE(cylinder);
  EXPECT_FLOAT_EQ(cylinder->radius, 4.0f);
  EXPECT_FLOAT_EQ(cylinder->pose.position.z, 2.0f);
}

TEST(TestXrQuadLayout, NearerLayersShareTheCenterAndShrinkTheRadius)
{
  const LayerOffsets offsets{0.1f, 0.2f};
  const auto video = ComputeLayerCylinder(XrLayerKind::VIDEO, 2.5f, 3.2f, offsets, 1920, 1080, 0.5f);
  const auto gui = ComputeLayerCylinder(XrLayerKind::GUI, 2.5f, 3.2f, offsets, 1920, 1080, 0.5f);
  ASSERT_TRUE(video);
  ASSERT_TRUE(gui);
  EXPECT_FLOAT_EQ(gui->pose.position.z, video->pose.position.z);
  EXPECT_FLOAT_EQ(gui->radius, video->radius - 0.2f);
  EXPECT_NEAR(gui->centralAngle * gui->radius, 3.2f, 1e-5f);
}

TEST(TestXrQuadLayout, CentralAngleStaysBelowAFullTurn)
{
  const auto cylinder =
      ComputeLayerCylinder(XrLayerKind::VIDEO, 1.0f, 20.0f, {0.1f, 0.2f}, 1920, 1080, 1.0f);
  ASSERT_TRUE(cylinder);
  EXPECT_LT(cylinder->centralAngle, 6.2831853f);
}

TEST(TestXrQuadLayout, VideoFillingTheImageIsNotCropped)
{
  EXPECT_FALSE(ComputeVideoCrop({{0, 0}, {3840, 2160}}, 3840, 2160, false));
  EXPECT_FALSE(ComputeVideoCrop({{-100, -50}, {4040, 2260}}, 3840, 2160, false));
}

TEST(TestXrQuadLayout, EmptyVideoRectIsNotCropped)
{
  EXPECT_FALSE(ComputeVideoCrop({{0, 0}, {0, 0}}, 3840, 2160, false));
  EXPECT_FALSE(ComputeVideoCrop({{4000, 0}, {100, 100}}, 3840, 2160, false));
  EXPECT_FALSE(ComputeVideoCrop({{0, 0}, {100, 100}}, 0, 0, false));
}

TEST(TestXrQuadLayout, LetterboxedVideoIsCroppedToItsRows)
{
  const auto crop = ComputeVideoCrop({{0, 276}, {3840, 1608}}, 3840, 2160, false);

  ASSERT_TRUE(crop);
  EXPECT_EQ(crop->imageRect.offset.x, 0);
  EXPECT_EQ(crop->imageRect.offset.y, 276);
  EXPECT_EQ(crop->imageRect.extent.width, 3840);
  EXPECT_EQ(crop->imageRect.extent.height, 1608);
  EXPECT_FLOAT_EQ(crop->scaleX, 1.0f);
  EXPECT_FLOAT_EQ(crop->scaleY, 1608.0f / 2160.0f);
  EXPECT_FLOAT_EQ(crop->offsetX, 0.0f);
  EXPECT_FLOAT_EQ(crop->offsetY, 0.0f);
}

TEST(TestXrQuadLayout, PillarboxedVideoOnAnUltrawideLayerIsCroppedToItsColumns)
{
  const auto crop = ComputeVideoCrop({{960, 0}, {1920, 1080}}, 3840, 1080, false);

  ASSERT_TRUE(crop);
  EXPECT_EQ(crop->imageRect.offset.x, 960);
  EXPECT_EQ(crop->imageRect.extent.width, 1920);
  EXPECT_FLOAT_EQ(crop->scaleX, 0.5f);
  EXPECT_FLOAT_EQ(crop->scaleY, 1.0f);
  EXPECT_FLOAT_EQ(crop->offsetX, 0.0f);
}

TEST(TestXrQuadLayout, VideoRectIsClampedToTheImage)
{
  const auto crop = ComputeVideoCrop({{-100, 276}, {1100, 1608}}, 1000, 2160, false);

  ASSERT_TRUE(crop);
  EXPECT_EQ(crop->imageRect.offset.x, 0);
  EXPECT_EQ(crop->imageRect.extent.width, 1000);
  EXPECT_FLOAT_EQ(crop->scaleX, 1.0f);
}

TEST(TestXrQuadLayout, VideoCropRowsCountFromTheBottomWhenTheImageDoes)
{
  const auto crop = ComputeVideoCrop({{0, 0}, {3840, 1000}}, 3840, 2160, true);

  ASSERT_TRUE(crop);
  EXPECT_EQ(crop->imageRect.offset.y, 1160);
  EXPECT_FLOAT_EQ(crop->offsetY, (2160.0f / 2.0f - 500.0f) / 2160.0f);
}

TEST(TestXrQuadLayout, OffCenterVideoMovesTheCropUpAndRight)
{
  const auto crop = ComputeVideoCrop({{1920, 0}, {1920, 1080}}, 3840, 2160, false);

  ASSERT_TRUE(crop);
  EXPECT_FLOAT_EQ(crop->offsetX, 0.25f);
  EXPECT_FLOAT_EQ(crop->offsetY, 0.25f);
}

TEST(TestXrQuadLayout, CroppedQuadKeepsItsPixelDensity)
{
  const GuiQuad full = ComputeGuiQuad(2.0f, 3.2f, 3840, 2160);
  const auto crop = ComputeVideoCrop({{0, 276}, {3840, 1608}}, 3840, 2160, false);
  ASSERT_TRUE(crop);

  const GuiQuad quad = ApplyVideoCrop(full, *crop);

  EXPECT_FLOAT_EQ(quad.size.width, 3.2f);
  EXPECT_FLOAT_EQ(quad.size.height, 1.8f * 1608.0f / 2160.0f);
  EXPECT_NEAR(quad.size.width / crop->imageRect.extent.width,
              full.size.width / 3840.0f, 1e-7f);
  EXPECT_NEAR(quad.size.height / crop->imageRect.extent.height,
              full.size.height / 2160.0f, 1e-7f);
  EXPECT_FLOAT_EQ(quad.pose.position.z, full.pose.position.z);
}

TEST(TestXrQuadLayout, CroppedQuadIsPlacedWhereThePictureWas)
{
  const GuiQuad full = ComputeGuiQuad(2.0f, 3.2f, 3840, 2160);
  const auto crop = ComputeVideoCrop({{1920, 0}, {1920, 1080}}, 3840, 2160, false);
  ASSERT_TRUE(crop);

  const GuiQuad quad = ApplyVideoCrop(full, *crop);

  EXPECT_FLOAT_EQ(quad.pose.position.x, 0.8f);
  EXPECT_FLOAT_EQ(quad.pose.position.y, 0.45f);
  EXPECT_FLOAT_EQ(quad.size.width, 1.6f);
  EXPECT_FLOAT_EQ(quad.size.height, 0.9f);
}

TEST(TestXrQuadLayout, CroppedCylinderKeepsItsPixelDensity)
{
  const auto full = ComputeLayerCylinder(XrLayerKind::VIDEO, 2.0f, 3.2f, OFFSETS, 3840, 2160, 0.5f);
  ASSERT_TRUE(full);
  const auto crop = ComputeVideoCrop({{0, 276}, {3840, 1608}}, 3840, 2160, false);
  ASSERT_TRUE(crop);

  const GuiCylinder cylinder = ApplyVideoCrop(*full, *crop);

  const float fullHeight = full->radius * full->centralAngle / full->aspectRatio;
  const float height = cylinder.radius * cylinder.centralAngle / cylinder.aspectRatio;
  EXPECT_FLOAT_EQ(cylinder.centralAngle, full->centralAngle);
  EXPECT_NEAR(height, fullHeight * crop->scaleY, 1e-6f);
  EXPECT_FLOAT_EQ(cylinder.radius, full->radius);
}

TEST(TestXrQuadLayout, CroppedCylinderTurnsTowardsTheSideOfThePicture)
{
  const auto full = ComputeLayerCylinder(XrLayerKind::VIDEO, 2.0f, 3.2f, OFFSETS, 3840, 2160, 0.5f);
  ASSERT_TRUE(full);
  const auto crop = ComputeVideoCrop({{1920, 0}, {1920, 2160}}, 3840, 2160, false);
  ASSERT_TRUE(crop);

  const GuiCylinder cylinder = ApplyVideoCrop(*full, *crop);

  // A turn about y by a negative angle takes the arc's center (-z) towards +x.
  EXPECT_FLOAT_EQ(cylinder.centralAngle, full->centralAngle / 2.0f);
  EXPECT_LT(cylinder.pose.orientation.y, 0.0f);
  EXPECT_NEAR(2.0f * std::asin(-cylinder.pose.orientation.y), 0.25f * full->centralAngle, 1e-5f);
}

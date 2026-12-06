/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/XrPanelPose.h"

#include <cmath>

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
XrVector3f Rotate(const XrQuaternionf& q, const XrVector3f& v)
{
  const XrVector3f cross{q.y * v.z - q.z * v.y, q.z * v.x - q.x * v.z, q.x * v.y - q.y * v.x};
  const XrVector3f cross2{q.y * cross.z - q.z * cross.y, q.z * cross.x - q.x * cross.z,
                          q.x * cross.y - q.y * cross.x};
  return {v.x + 2.0f * (q.w * cross.x + cross2.x), v.y + 2.0f * (q.w * cross.y + cross2.y),
          v.z + 2.0f * (q.w * cross.z + cross2.z)};
}

constexpr XrExtent2Di IMAGE{744, 308};

XrOverlayPlacement Place(XrHand hand, XrPanelPose pose, float width = 0.2f)
{
  return PlacePanelOnController({hand, pose}, width, IMAGE);
}

//! The point of the quad's edge that the page is anchored on, which does not move with the width:
//! the viewer's left edge for the right hand, the viewer's right edge for the left hand.
XrVector3f AnchoredEdge(XrHand hand, float width)
{
  const XrOverlayPlacement placed = Place(hand, XrPanelPose::BOOK, width);
  const XrVector3f right = Rotate(placed.quad.pose.orientation, {1.0f, 0.0f, 0.0f});
  const float sign = hand == XrHand::RIGHT ? -1.0f : 1.0f;
  const float half = width * 0.5f;
  return {placed.quad.pose.position.x + sign * right.x * half,
          placed.quad.pose.position.y + sign * right.y * half,
          placed.quad.pose.position.z + sign * right.z * half};
}
} // namespace

TEST(TestXrPanelPose, MountsFollowTheSettingValues)
{
  const XrPanelMount fallback{XrHand::LEFT, XrPanelPose::UNDERSIDE};
  EXPECT_EQ(MountFromSetting(0, fallback), (XrPanelMount{XrHand::LEFT, XrPanelPose::BOOK}));
  EXPECT_EQ(MountFromSetting(1, fallback), (XrPanelMount{XrHand::LEFT, XrPanelPose::UNDERSIDE}));
  EXPECT_EQ(MountFromSetting(2, fallback), (XrPanelMount{XrHand::RIGHT, XrPanelPose::BOOK}));
  EXPECT_EQ(MountFromSetting(3, fallback), (XrPanelMount{XrHand::RIGHT, XrPanelPose::UNDERSIDE}));
  EXPECT_EQ(MountFromSetting(4, fallback), fallback);
  EXPECT_EQ(MountFromSetting(-1, fallback), fallback);
}

TEST(TestXrPanelPose, TheOtherControllerPoints)
{
  EXPECT_EQ(PointingHand(XrHand::LEFT), XrHand::RIGHT);
  EXPECT_EQ(PointingHand(XrHand::RIGHT), XrHand::LEFT);
}

TEST(TestXrPanelPose, IsAttachedToTheMountsHand)
{
  EXPECT_EQ(Place(XrHand::LEFT, XrPanelPose::BOOK).space, XrOverlaySpace::LEFT_CONTROLLER);
  EXPECT_EQ(Place(XrHand::RIGHT, XrPanelPose::BOOK).space, XrOverlaySpace::RIGHT_CONTROLLER);
  EXPECT_EQ(Place(XrHand::LEFT, XrPanelPose::UNDERSIDE).space, XrOverlaySpace::LEFT_CONTROLLER);
  EXPECT_EQ(Place(XrHand::RIGHT, XrPanelPose::UNDERSIDE).space, XrOverlaySpace::RIGHT_CONTROLLER);
}

TEST(TestXrPanelPose, HeightFollowsTheImageAndWidthIsTheRequested)
{
  const XrOverlayPlacement placed = Place(XrHand::RIGHT, XrPanelPose::BOOK, 0.3f);
  EXPECT_FLOAT_EQ(placed.quad.size.width, 0.3f);
  EXPECT_NEAR(placed.quad.size.height, 0.3f * 308.0f / 744.0f, 1e-6f);
}

TEST(TestXrPanelPose, BookOrientationsAreUnitAndTheTextTopPointsAlongTheController)
{
  for (const XrHand hand : {XrHand::LEFT, XrHand::RIGHT})
  {
    const XrQuaternionf q = Place(hand, XrPanelPose::BOOK).quad.pose.orientation;
    EXPECT_NEAR(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w, 1.0f, 1e-5f);
    const XrVector3f top = Rotate(q, {0.0f, 1.0f, 0.0f});
    EXPECT_NEAR(top.z, -1.0f, 1e-4f);
  }
}

TEST(TestXrPanelPose, RightBookFacesTowardsMinusYAndMinusX)
{
  const XrVector3f normal =
      Rotate(Place(XrHand::RIGHT, XrPanelPose::BOOK).quad.pose.orientation, {0.0f, 0.0f, 1.0f});
  EXPECT_LT(normal.x, 0.0f);
  EXPECT_NEAR(normal.x, normal.y, 1e-4f);
  EXPECT_NEAR(normal.z, 0.0f, 1e-5f);
}

TEST(TestXrPanelPose, LeftBookIsTheRightBooksMirrorImage)
{
  const XrOverlayPlacement right = Place(XrHand::RIGHT, XrPanelPose::BOOK);
  const XrOverlayPlacement left = Place(XrHand::LEFT, XrPanelPose::BOOK);

  EXPECT_NEAR(left.quad.pose.position.x, -right.quad.pose.position.x, 1e-5f);
  EXPECT_NEAR(left.quad.pose.position.y, right.quad.pose.position.y, 1e-5f);
  EXPECT_NEAR(left.quad.pose.position.z, right.quad.pose.position.z, 1e-5f);

  const XrVector3f nr = Rotate(right.quad.pose.orientation, {0.0f, 0.0f, 1.0f});
  const XrVector3f nl = Rotate(left.quad.pose.orientation, {0.0f, 0.0f, 1.0f});
  EXPECT_NEAR(nl.x, -nr.x, 1e-4f);
  EXPECT_NEAR(nl.y, nr.y, 1e-4f);
  EXPECT_NEAR(nl.z, nr.z, 1e-4f);
}

TEST(TestXrPanelPose, TextReadsLeftToRightForTheViewerOnBothHands)
{
  // The viewer's right is up x normal for a quad whose x axis is its right.
  for (const XrHand hand : {XrHand::LEFT, XrHand::RIGHT})
  {
    const XrQuaternionf q = Place(hand, XrPanelPose::BOOK).quad.pose.orientation;
    const XrVector3f x = Rotate(q, {1.0f, 0.0f, 0.0f});
    const XrVector3f y = Rotate(q, {0.0f, 1.0f, 0.0f});
    const XrVector3f z = Rotate(q, {0.0f, 0.0f, 1.0f});
    const XrVector3f cross{x.y * y.z - x.z * y.y, x.z * y.x - x.x * y.z, x.x * y.y - x.y * y.x};
    EXPECT_NEAR(cross.x, z.x, 1e-4f);
    EXPECT_NEAR(cross.y, z.y, 1e-4f);
    EXPECT_NEAR(cross.z, z.z, 1e-4f);
  }
}

TEST(TestXrPanelPose, BookIsAnchoredOnAnEdgeThatStaysPutWhenTheWidthChanges)
{
  for (const XrHand hand : {XrHand::LEFT, XrHand::RIGHT})
  {
    const XrVector3f narrow = AnchoredEdge(hand, 0.1f);
    const XrVector3f wide = AnchoredEdge(hand, 0.4f);
    EXPECT_NEAR(narrow.x, wide.x, 1e-5f);
    EXPECT_NEAR(narrow.y, wide.y, 1e-5f);
    EXPECT_NEAR(narrow.z, wide.z, 1e-5f);
  }
}

TEST(TestXrPanelPose, RightBookExtendsAwayFromItsAnchoredEdge)
{
  const XrOverlayPlacement placed = Place(XrHand::RIGHT, XrPanelPose::BOOK, 0.4f);
  const XrVector3f edge = AnchoredEdge(XrHand::RIGHT, 0.4f);
  // The center is to the viewer's right of the edge by half the width.
  const XrVector3f right = Rotate(placed.quad.pose.orientation, {1.0f, 0.0f, 0.0f});
  EXPECT_NEAR((placed.quad.pose.position.x - edge.x) * right.x +
                  (placed.quad.pose.position.y - edge.y) * right.y +
                  (placed.quad.pose.position.z - edge.z) * right.z,
              0.2f, 1e-5f);
}

TEST(TestXrPanelPose, UndersideIsTheSameOnBothHandsBehindTheGripFacingBack)
{
  for (const XrHand hand : {XrHand::LEFT, XrHand::RIGHT})
  {
    const XrPosef pose = Place(hand, XrPanelPose::UNDERSIDE).quad.pose;
    EXPECT_FLOAT_EQ(pose.position.x, 0.0f);
    EXPECT_FLOAT_EQ(pose.position.y, 0.0f);
    EXPECT_GT(pose.position.z, 0.0f);
    EXPECT_NEAR(Rotate(pose.orientation, {0.0f, 0.0f, 1.0f}).z, 1.0f, 1e-5f);
    EXPECT_NEAR(Rotate(pose.orientation, {0.0f, 1.0f, 0.0f}).y, 1.0f, 1e-5f);
  }
}

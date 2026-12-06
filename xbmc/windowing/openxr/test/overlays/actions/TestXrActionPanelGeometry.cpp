/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/actions/XrActionPanelGeometry.h"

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

XrOverlayContext MakeContext()
{
  XrOverlayContext context;
  context.imageRect = {{0, 0}, ComputePanelLayout(8).size};
  return context;
}

// A quad 1 m wide and 2 m high, one meter in front of the origin, facing it.
GuiQuad MakeQuad()
{
  GuiQuad quad{};
  quad.pose.orientation.w = 1.0f;
  quad.pose.position.z = -1.0f;
  quad.size = {1.0f, 2.0f};
  return quad;
}

XrPosef RayFrom(float x, float y, float z)
{
  XrPosef ray{};
  ray.orientation.w = 1.0f;
  ray.position = {x, y, z};
  return ray;
}
} // namespace

TEST(TestXrActionPanelLayout, SizeHasPaddingAroundAndSpacingBetweenButtons)
{
  const XrPanelLayout one = ComputePanelLayout(1);
  const XrPanelLayout three = ComputePanelLayout(3);

  ASSERT_EQ(three.buttons.size(), 3u);
  EXPECT_EQ(one.size.width, three.size.width);
  EXPECT_GT(three.size.height, 3 * one.buttons[0].extent.height);

  const XrRect2Di& first = three.buttons.front();
  const XrRect2Di& last = three.buttons.back();
  EXPECT_GT(first.offset.x, 0);
  EXPECT_GT(first.offset.y, 0);
  EXPECT_EQ(three.size.width - (first.offset.x + first.extent.width), first.offset.x);
  EXPECT_EQ(three.size.height - (last.offset.y + last.extent.height), first.offset.y);
  EXPECT_GT(three.buttons[1].offset.y, first.offset.y + first.extent.height);
}

TEST(TestXrActionPanelLayout, ButtonAtFindsButtonsAndNotPaddingOrGaps)
{
  const XrPanelLayout layout = ComputePanelLayout(3);
  const auto center = [&layout](size_t i)
  {
    const XrRect2Di& r = layout.buttons[i];
    return XrVector2f{static_cast<float>(r.offset.x + r.extent.width / 2),
                      static_cast<float>(r.offset.y + r.extent.height / 2)};
  };

  for (size_t i = 0; i < 3; ++i)
    EXPECT_EQ(ButtonAt(layout, center(i).x, center(i).y), static_cast<int>(i));

  EXPECT_EQ(ButtonAt(layout, 1.0f, 1.0f), -1);
  const XrRect2Di& first = layout.buttons[0];
  EXPECT_EQ(ButtonAt(layout, center(0).x, static_cast<float>(first.offset.y + first.extent.height)),
            -1);
  EXPECT_EQ(ButtonAt(layout, -5.0f, center(0).y), -1);
}

TEST(TestXrActionPanelLayout, NoButtonsStillHasAPaddedSize)
{
  const XrPanelLayout layout = ComputePanelLayout(0);
  EXPECT_TRUE(layout.buttons.empty());
  EXPECT_GT(layout.size.height, 0);
  EXPECT_EQ(ButtonAt(layout, 40.0f, 40.0f), -1);
}

TEST(TestXrActionPanelPlacement, IsAttachedToTheRightController)
{
  EXPECT_EQ(PlaceActionPanel(MakeContext()).space, XrOverlaySpace::RIGHT_CONTROLLER);
}

TEST(TestXrActionPanelPlacement, FacesHalfwayBetweenMinusYAndMinusX)
{
  const XrQuaternionf q = PlaceActionPanel(MakeContext()).quad.pose.orientation;
  const XrVector3f normal = Rotate(q, {0.0f, 0.0f, 1.0f});

  EXPECT_LT(normal.y, 0.0f);
  EXPECT_LT(normal.x, 0.0f);
  EXPECT_NEAR(normal.x, normal.y, 1e-4f);
  EXPECT_NEAR(normal.z, 0.0f, 1e-5f);
  EXPECT_NEAR(std::sqrt(normal.x * normal.x + normal.y * normal.y), 1.0f, 1e-5f);
}

TEST(TestXrActionPanelPlacement, TextTopPointsAlongTheControllerAndTheOrientationIsUnit)
{
  const XrQuaternionf q = PlaceActionPanel(MakeContext()).quad.pose.orientation;
  const XrVector3f top = Rotate(q, {0.0f, 1.0f, 0.0f});

  EXPECT_NEAR(top.z, -1.0f, 1e-4f);
  EXPECT_NEAR(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w, 1.0f, 1e-5f);
}

TEST(TestXrActionPanelPlacement, IsAttachedWhereThePlacementSays)
{
  XrOverlayContext context = MakeContext();
  context.placement.actionsMount = {XrHand::LEFT, XrPanelPose::UNDERSIDE};
  EXPECT_EQ(PlaceActionPanel(context).space, XrOverlaySpace::LEFT_CONTROLLER);
}

TEST(TestXrActionPanelPlacement, WidthSettingSizesTheQuadAndHeightFollowsTheImage)
{
  XrOverlayContext narrow = MakeContext();
  XrOverlayContext wide = MakeContext();
  wide.placement.actionsWidth = narrow.placement.actionsWidth * 2.0f;

  const XrOverlayPlacement a = PlaceActionPanel(narrow);
  const XrOverlayPlacement b = PlaceActionPanel(wide);
  const XrExtent2Di image = narrow.imageRect.extent;
  EXPECT_FLOAT_EQ(a.quad.size.width, narrow.placement.actionsWidth);
  EXPECT_FLOAT_EQ(b.quad.size.width, a.quad.size.width * 2.0f);
  EXPECT_NEAR(a.quad.size.height,
              a.quad.size.width * static_cast<float>(image.height) / static_cast<float>(image.width),
              1e-6f);
}

TEST(TestXrActionPanelIntersect, HitsTheCenterAndCornersOfTheFront)
{
  const GuiQuad quad = MakeQuad();

  const auto center = IntersectQuad(RayFrom(0.0f, 0.0f, 0.0f), quad);
  ASSERT_TRUE(center);
  EXPECT_NEAR(center->x, 0.5f, 1e-5f);
  EXPECT_NEAR(center->y, 0.5f, 1e-5f);

  // Fractions count from the top left; the quad's +y is up.
  const auto topLeft = IntersectQuad(RayFrom(-0.49f, 0.99f, 0.0f), quad);
  ASSERT_TRUE(topLeft);
  EXPECT_NEAR(topLeft->x, 0.01f, 1e-4f);
  EXPECT_NEAR(topLeft->y, 0.005f, 1e-4f);

  const auto bottomRight = IntersectQuad(RayFrom(0.49f, -0.99f, 0.0f), quad);
  ASSERT_TRUE(bottomRight);
  EXPECT_NEAR(bottomRight->x, 0.99f, 1e-4f);
  EXPECT_NEAR(bottomRight->y, 0.995f, 1e-4f);
}

TEST(TestXrActionPanelIntersect, MissesOutsideTheQuad)
{
  const GuiQuad quad = MakeQuad();
  EXPECT_FALSE(IntersectQuad(RayFrom(0.6f, 0.0f, 0.0f), quad));
  EXPECT_FALSE(IntersectQuad(RayFrom(0.0f, 1.1f, 0.0f), quad));
}

TEST(TestXrActionPanelIntersect, MissesFromBehindAndWhenPointingAway)
{
  const GuiQuad quad = MakeQuad();

  // Behind the quad, looking along -z: the plane is behind the ray.
  EXPECT_FALSE(IntersectQuad(RayFrom(0.0f, 0.0f, -2.0f), quad));

  // In front but turned half a turn about y, so it points away.
  XrPosef away = RayFrom(0.0f, 0.0f, 0.0f);
  away.orientation = {0.0f, 1.0f, 0.0f, 0.0f};
  EXPECT_FALSE(IntersectQuad(away, quad));

  // Parallel to the plane.
  XrPosef parallel = RayFrom(0.0f, 0.0f, 0.0f);
  parallel.orientation = {0.0f, 0.70710678f, 0.0f, 0.70710678f};
  EXPECT_FALSE(IntersectQuad(parallel, quad));
}

TEST(TestXrActionPanelIntersect, FollowsTheRayDirection)
{
  const GuiQuad quad = MakeQuad();

  // Turned 45 degrees to the left about y, a ray from the origin crosses x = -1 at z = -1.
  XrPosef ray = RayFrom(0.0f, 0.0f, 0.0f);
  ray.orientation = {0.0f, 0.38268343f, 0.0f, 0.92387953f};
  EXPECT_FALSE(IntersectQuad(ray, quad));

  ray.position = {0.8f, 0.0f, 0.0f};
  const auto hit = IntersectQuad(ray, quad);
  ASSERT_TRUE(hit);
  EXPECT_NEAR(hit->x, 0.5f - 0.2f, 1e-4f);
}

TEST(TestXrActionPanelIntersect, WorksForTheTiltedPanelAndHitsTheButtonUnderTheRay)
{
  const XrOverlayContext context = MakeContext();
  const GuiQuad quad = PlaceActionPanel(context).quad;
  const XrPanelLayout layout = ComputePanelLayout(8);

  // The ray has the panel's orientation, so it looks along -normal. It starts 30 cm in front of
  // the panel, level with the middle of the first button.
  const XrQuaternionf q = quad.pose.orientation;
  const XrVector3f normal = Rotate(q, {0.0f, 0.0f, 1.0f});
  const XrVector3f up = Rotate(q, {0.0f, 1.0f, 0.0f});
  const XrRect2Di& first = layout.buttons[0];
  const float firstCenter = static_cast<float>(first.offset.y + first.extent.height / 2) /
                            static_cast<float>(layout.size.height);
  const float lift = (0.5f - firstCenter) * quad.size.height;

  XrPosef ray{};
  ray.orientation = q;
  ray.position = {quad.pose.position.x + normal.x * 0.3f + up.x * lift,
                  quad.pose.position.y + normal.y * 0.3f + up.y * lift,
                  quad.pose.position.z + normal.z * 0.3f + up.z * lift};

  const auto hit = IntersectQuad(ray, quad);
  ASSERT_TRUE(hit);
  EXPECT_NEAR(hit->x, 0.5f, 1e-3f);
  EXPECT_NEAR(hit->y, firstCenter, 1e-3f);
  EXPECT_EQ(ButtonAt(layout, hit->x * static_cast<float>(layout.size.width),
                     hit->y * static_cast<float>(layout.size.height)),
            0);
}

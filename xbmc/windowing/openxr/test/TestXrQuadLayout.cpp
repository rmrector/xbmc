/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/XrQuadLayout.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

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

TEST(TestXrQuadLayout, ZeroGuiWidthGivesEmptyHeight)
{
  EXPECT_FLOAT_EQ(ComputeGuiQuad(2.0f, 3.0f, 0, 1080).size.height, 0.0f);
}

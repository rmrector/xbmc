/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrGuiSize.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

TEST(TestXrGuiSize, DisplayLeavesSizeToTheDisplay)
{
  const XrGuiSize size = ComputeGuiSize(static_cast<int>(XrGuiAspect::DISPLAY));

  EXPECT_EQ(size.width, 0);
  EXPECT_EQ(size.height, 0);
}

TEST(TestXrGuiSize, UnknownValueLeavesSizeToTheDisplay)
{
  EXPECT_EQ(ComputeGuiSize(-1).width, 0);
  EXPECT_EQ(ComputeGuiSize(99).width, 0);
}

TEST(TestXrGuiSize, UltrawideIs21To9)
{
  const XrGuiSize size = ComputeGuiSize(static_cast<int>(XrGuiAspect::ULTRAWIDE_21_9));
  EXPECT_EQ(size.width * 9, size.height * 21);

  // 2560x1080 is the usual ultrawide size and the one skins use for 21:9.
  const XrGuiSize light = ComputeGuiSize(static_cast<int>(XrGuiAspect::ULTRAWIDE_21_9_1080));
  EXPECT_NEAR(static_cast<double>(light.width) / light.height, 21.0 / 9.0, 0.05);
}

TEST(TestXrGuiSize, SuperwideIs32To9)
{
  for (const auto aspect : {XrGuiAspect::SUPERWIDE_32_9, XrGuiAspect::SUPERWIDE_32_9_1080})
  {
    const XrGuiSize size = ComputeGuiSize(static_cast<int>(aspect));
    EXPECT_EQ(size.width * 9, size.height * 32);
  }
}

TEST(TestXrGuiSize, StandardIs16To9)
{
  for (const auto aspect : {XrGuiAspect::STANDARD_16_9, XrGuiAspect::STANDARD_16_9_1080})
  {
    const XrGuiSize size = ComputeGuiSize(static_cast<int>(aspect));
    EXPECT_EQ(size.width * 9, size.height * 16);
  }
}

TEST(TestXrGuiSize, LightSizesAre1080High)
{
  EXPECT_EQ(ComputeGuiSize(static_cast<int>(XrGuiAspect::STANDARD_16_9_1080)).height, 1080);
  EXPECT_EQ(ComputeGuiSize(static_cast<int>(XrGuiAspect::ULTRAWIDE_21_9_1080)).height, 1080);
  EXPECT_EQ(ComputeGuiSize(static_cast<int>(XrGuiAspect::SUPERWIDE_32_9_1080)).height, 1080);
}

TEST(TestXrGuiSize, PixelCountStaysNearFourK)
{
  constexpr int FOUR_K = 3840 * 2160;

  for (const auto aspect : {XrGuiAspect::ULTRAWIDE_21_9, XrGuiAspect::SUPERWIDE_32_9})
  {
    const XrGuiSize size = ComputeGuiSize(static_cast<int>(aspect));
    EXPECT_LE(size.width * size.height, FOUR_K * 21 / 20);
  }
}

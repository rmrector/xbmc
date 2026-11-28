/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/timing/XrGpuTimer.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

TEST(TestXrGpuFrameSums, SumsTheSpansOfAFrame)
{
  CXrGpuFrameSums sums;
  sums.Add(3, 1.0f);
  sums.Add(3, 2.5f);

  const std::vector<float> frames = sums.Take(4);
  ASSERT_EQ(frames.size(), 1u);
  EXPECT_FLOAT_EQ(frames[0], 3.5f);
}

TEST(TestXrGpuFrameSums, KeepsTheOpenFrame)
{
  CXrGpuFrameSums sums;
  sums.Add(1, 1.0f);
  sums.Add(2, 4.0f);

  const std::vector<float> first = sums.Take(2);
  ASSERT_EQ(first.size(), 1u);
  EXPECT_FLOAT_EQ(first[0], 1.0f);

  EXPECT_TRUE(sums.Take(2).empty());

  const std::vector<float> second = sums.Take(3);
  ASSERT_EQ(second.size(), 1u);
  EXPECT_FLOAT_EQ(second[0], 4.0f);
}

TEST(TestXrGpuFrameSums, ReturnsFramesOldestFirst)
{
  CXrGpuFrameSums sums;
  sums.Add(5, 5.0f);
  sums.Add(6, 6.0f);
  sums.Add(7, 7.0f);

  const std::vector<float> frames = sums.Take(7);
  ASSERT_EQ(frames.size(), 2u);
  EXPECT_FLOAT_EQ(frames[0], 5.0f);
  EXPECT_FLOAT_EQ(frames[1], 6.0f);
}

TEST(TestXrGpuFrameSums, NothingPending)
{
  CXrGpuFrameSums sums;
  EXPECT_TRUE(sums.Take(100).empty());
}

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/timing/XrRefreshRate.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
const std::vector<float> FRAME{144.0f, 72.0f, 120.0f, 90.0f};
const std::vector<float> QUEST{72.0f, 90.0f, 120.0f};
} // namespace

TEST(TestXrRefreshRate, FilmMatchesTheLowestMultiple)
{
  EXPECT_FLOAT_EQ(ChooseDisplayRefreshRate(24.0f, FRAME), 72.0f);
  EXPECT_FLOAT_EQ(ChooseDisplayRefreshRate(24.0f, {96.0f, 120.0f}), 96.0f);
}

TEST(TestXrRefreshRate, NtscRatesMatchTheirMultiples)
{
  EXPECT_FLOAT_EQ(ChooseDisplayRefreshRate(24000.0f / 1001.0f, FRAME), 72.0f);
  EXPECT_FLOAT_EQ(ChooseDisplayRefreshRate(30000.0f / 1001.0f, QUEST), 90.0f);
  EXPECT_FLOAT_EQ(ChooseDisplayRefreshRate(60000.0f / 1001.0f, QUEST), 120.0f);
}

TEST(TestXrRefreshRate, ContentAtTheDisplayRateIsAMultipleOfOne)
{
  EXPECT_FLOAT_EQ(ChooseDisplayRefreshRate(90.0f, QUEST), 90.0f);
}

TEST(TestXrRefreshRate, NoMultipleGivesTheClosestCadence)
{
  const std::vector<float> all{72.0f, 80.0f, 90.0f, 96.0f, 108.0f, 120.0f, 144.0f};
  EXPECT_FLOAT_EQ(ChooseDisplayRefreshRate(50.0f, all), 96.0f);
  EXPECT_FLOAT_EQ(ChooseDisplayRefreshRate(50.0f, QUEST), 90.0f);
  EXPECT_FLOAT_EQ(ChooseDisplayRefreshRate(25.0f, QUEST), 72.0f);
  EXPECT_FLOAT_EQ(ChooseDisplayRefreshRate(144.0f, QUEST), 120.0f);
}

TEST(TestXrRefreshRate, NearestSupportedRate)
{
  EXPECT_FLOAT_EQ(NearestSupportedRate(96.0f, QUEST), 90.0f);
  EXPECT_FLOAT_EQ(NearestSupportedRate(108.0f, QUEST), 120.0f);
  EXPECT_FLOAT_EQ(NearestSupportedRate(80.0f, QUEST), 72.0f);
  EXPECT_FLOAT_EQ(NearestSupportedRate(90.0f, FRAME), 90.0f);
  EXPECT_FLOAT_EQ(NearestSupportedRate(90.0f, {}), 90.0f);
}

TEST(TestXrRefreshRate, NothingToMatch)
{
  EXPECT_FLOAT_EQ(ChooseDisplayRefreshRate(0.0f, FRAME), 0.0f);
  EXPECT_FLOAT_EQ(ChooseDisplayRefreshRate(24.0f, {}), 0.0f);
}

TEST(TestXrRefreshRate, PolicyRequestsOncePerChange)
{
  CXrRefreshRatePolicy policy;

  const auto first = policy.Update(24.0f, true, QUEST);
  ASSERT_TRUE(first.has_value());
  EXPECT_FLOAT_EQ(*first, 72.0f);
  EXPECT_FALSE(policy.Update(24.0f, true, QUEST).has_value());
}

TEST(TestXrRefreshRate, PolicyRestoresTheDefaultWhenVideoStops)
{
  CXrRefreshRatePolicy policy;
  policy.Update(24.0f, true, QUEST);

  const auto restored = policy.Update(0.0f, true, QUEST);
  ASSERT_TRUE(restored.has_value());
  EXPECT_FLOAT_EQ(*restored, 0.0f);
  EXPECT_FALSE(policy.Update(0.0f, true, QUEST).has_value());
}

TEST(TestXrRefreshRate, PolicyKeepsTheRateWhenNotToRestore)
{
  CXrRefreshRatePolicy policy;
  policy.Update(24.0f, false, QUEST);

  EXPECT_FALSE(policy.Update(0.0f, false, QUEST).has_value());
}

TEST(TestXrRefreshRate, PolicyDoesNothingWithNoRatesToChooseFrom)
{
  CXrRefreshRatePolicy policy;

  EXPECT_FALSE(policy.Update(25.0f, true, {}).has_value());
}

TEST(TestXrRefreshRate, PolicyUsesTheClosestCadenceForUnmatchedContent)
{
  CXrRefreshRatePolicy policy;
  policy.Update(24.0f, true, QUEST);

  const auto next = policy.Update(50.0f, true, QUEST);
  ASSERT_TRUE(next.has_value());
  EXPECT_FLOAT_EQ(*next, 90.0f);
}

TEST(TestXrRefreshRate, PolicyAppliesTheIdleRateAtTheStart)
{
  CXrRefreshRatePolicy policy;

  const auto first = policy.Update(0.0f, false, QUEST, 90.0f);
  ASSERT_TRUE(first.has_value());
  EXPECT_FLOAT_EQ(*first, 90.0f);
  EXPECT_FALSE(policy.Update(0.0f, false, QUEST, 90.0f).has_value());
}

TEST(TestXrRefreshRate, PolicyReturnsToTheIdleRateWhenVideoStopsOrDoesNotMatch)
{
  CXrRefreshRatePolicy policy;
  policy.Update(0.0f, true, QUEST, 90.0f);
  EXPECT_FLOAT_EQ(*policy.Update(24.0f, true, QUEST, 90.0f), 72.0f);
  EXPECT_FLOAT_EQ(*policy.Update(0.0f, true, QUEST, 90.0f), 90.0f);
  policy.Update(24.0f, true, QUEST, 90.0f);
  EXPECT_FLOAT_EQ(*policy.Update(25.0f, true, {}, 90.0f), 90.0f);
}

TEST(TestXrRefreshRate, PolicyFollowsAChangedIdleRate)
{
  CXrRefreshRatePolicy policy;
  policy.Update(0.0f, true, QUEST, 90.0f);

  EXPECT_FLOAT_EQ(*policy.Update(0.0f, true, QUEST, 120.0f), 120.0f);
}

TEST(TestXrRefreshRate, PolicyAsksAgainAfterAReset)
{
  CXrRefreshRatePolicy policy;
  policy.Update(24.0f, true, QUEST);
  policy.Reset();

  const auto again = policy.Update(24.0f, true, QUEST);
  ASSERT_TRUE(again.has_value());
  EXPECT_FLOAT_EQ(*again, 72.0f);
}

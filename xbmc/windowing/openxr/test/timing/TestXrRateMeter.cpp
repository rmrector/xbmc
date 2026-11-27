/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/timing/XrRateMeter.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
constexpr int64_t MS = 1'000'000;

// Feeds events 10 ms apart for \p count events; each takes \p valueMs.
int64_t Feed(CXrRateMeter& meter, int64_t start, int count, float valueMs)
{
  int64_t now = start;
  for (int i = 0; i < count; ++i)
  {
    meter.Add(now, valueMs);
    now += 10 * MS;
  }
  return now;
}
} // namespace

TEST(TestXrRateMeter, NothingPublishedBeforeTheFirstWindowCloses)
{
  CXrRateMeter meter;
  const int64_t now = Feed(meter, 0, 50, 4.0f);

  EXPECT_FLOAT_EQ(meter.Get(now).rate, 0.0f);
}

TEST(TestXrRateMeter, PublishesRateAverageAndMaximumOfAWindow)
{
  CXrRateMeter meter;
  Feed(meter, 0, 100, 4.0f);
  meter.Add(1000 * MS, 10.0f);

  const XrRateStats stats = meter.Get(1000 * MS);
  EXPECT_NEAR(stats.rate, 101.0f, 0.5f);
  EXPECT_NEAR(stats.averageMs, (100 * 4.0f + 10.0f) / 101.0f, 1e-3f);
  EXPECT_FLOAT_EQ(stats.maxMs, 10.0f);
}

TEST(TestXrRateMeter, KeepsTheLastWindowWhileTheNextFills)
{
  CXrRateMeter meter;
  Feed(meter, 0, 100, 4.0f);
  meter.Add(1000 * MS, 4.0f);
  Feed(meter, 1010 * MS, 10, 20.0f);

  EXPECT_FLOAT_EQ(meter.Get(1100 * MS).maxMs, 4.0f);
}

TEST(TestXrRateMeter, ReportsZeroAfterTwoQuietWindows)
{
  CXrRateMeter meter;
  Feed(meter, 0, 100, 4.0f);
  meter.Add(1000 * MS, 4.0f);

  EXPECT_GT(meter.Get(1500 * MS).rate, 0.0f);
  EXPECT_FLOAT_EQ(meter.Get(3000 * MS).rate, 0.0f);
}

TEST(TestXrRateMeter, RestartsAfterAGap)
{
  CXrRateMeter meter;
  Feed(meter, 0, 100, 4.0f);
  meter.Add(1000 * MS, 4.0f);

  const int64_t resume = 5000 * MS;
  const int64_t now = Feed(meter, resume, 100, 8.0f);
  meter.Add(now + 10 * MS, 8.0f);

  const XrRateStats stats = meter.Get(now + 10 * MS);
  EXPECT_FLOAT_EQ(stats.averageMs, 8.0f);
}

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/timing/XrFrameClock.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
// 90 Hz
constexpr XrDuration PERIOD = 11111111;
constexpr XrTime START = 5'000'000'000;
} // namespace

TEST(TestXrFrameClock, FirstFrameHasNoVblanks)
{
  CXrFrameClock clock;
  EXPECT_EQ(clock.OnFrame(START, PERIOD), 0);
}

TEST(TestXrFrameClock, OnePeriodIsOneVblank)
{
  CXrFrameClock clock;
  clock.OnFrame(START, PERIOD);
  EXPECT_EQ(clock.OnFrame(START + PERIOD, PERIOD), 1);
  EXPECT_EQ(clock.OnFrame(START + 2 * PERIOD, PERIOD), 1);
}

TEST(TestXrFrameClock, SkippedFramesCountAsVblanks)
{
  CXrFrameClock clock;
  clock.OnFrame(START, PERIOD);
  EXPECT_EQ(clock.OnFrame(START + 4 * PERIOD, PERIOD), 4);
}

TEST(TestXrFrameClock, JitterIsRoundedAway)
{
  CXrFrameClock clock;
  clock.OnFrame(START, PERIOD);
  EXPECT_EQ(clock.OnFrame(START + PERIOD + PERIOD / 10, PERIOD), 1);
  EXPECT_EQ(clock.OnFrame(START + 2 * PERIOD, PERIOD), 1);
}

TEST(TestXrFrameClock, TimeThatDoesNotAdvanceIsIgnored)
{
  CXrFrameClock clock;
  clock.OnFrame(START, PERIOD);
  EXPECT_EQ(clock.OnFrame(START, PERIOD), 0);
  EXPECT_EQ(clock.OnFrame(START - PERIOD, PERIOD), 0);
  // Counting continues from the latest time seen.
  EXPECT_EQ(clock.OnFrame(START + PERIOD, PERIOD), 1);
}

TEST(TestXrFrameClock, UnknownPeriodCountsNothing)
{
  CXrFrameClock clock;
  clock.OnFrame(START, 0);
  EXPECT_EQ(clock.OnFrame(START + PERIOD, 0), 0);
  EXPECT_FLOAT_EQ(clock.GetFps(), 0.0f);
}

TEST(TestXrFrameClock, LongStallIsClamped)
{
  CXrFrameClock clock;
  clock.OnFrame(START, PERIOD);
  EXPECT_EQ(clock.OnFrame(START + 100000 * PERIOD, PERIOD), CXrFrameClock::MAX_VBLANKS);
}

TEST(TestXrFrameClock, FpsFollowsThePeriod)
{
  CXrFrameClock clock;
  clock.OnFrame(START, PERIOD);
  EXPECT_NEAR(clock.GetFps(), 90.0f, 0.001f);

  clock.OnFrame(START + PERIOD, 8333333);
  EXPECT_NEAR(clock.GetFps(), 120.0f, 0.001f);
}

TEST(TestXrFrameTimer, TakeReturnsVblanksSinceTheLastTake)
{
  CXrFrameTimer timer;
  timer.Publish({START, PERIOD, 100, -1.0f});
  timer.Publish({START + PERIOD, PERIOD, 200, -1.0f});
  timer.Publish({START + 3 * PERIOD, PERIOD, 300, -1.0f});

  int vblanks = 0;
  int64_t hostTime = 0;
  ASSERT_TRUE(timer.Take(vblanks, hostTime));
  EXPECT_EQ(vblanks, 3);
  EXPECT_EQ(hostTime, 300);
  EXPECT_FALSE(timer.Take(vblanks, hostTime));
}

TEST(TestXrFrameTimer, FirstFrameGivesNothingToTake)
{
  CXrFrameTimer timer;
  timer.Publish({START, PERIOD, 100, -1.0f});

  int vblanks = 0;
  int64_t hostTime = 0;
  EXPECT_FALSE(timer.Take(vblanks, hostTime));
  EXPECT_NEAR(timer.GetFps(), 90.0f, 0.001f);
}

TEST(TestXrFrameTimer, PublishSignalsTheEvent)
{
  CXrFrameTimer timer;
  EXPECT_FALSE(timer.GetEvent().Signaled());
  timer.Publish({START, PERIOD, 100, -1.0f});
  EXPECT_TRUE(timer.GetEvent().Signaled());
}

TEST(TestXrFrameTimer, LatencyIsUnknownUntilMeasured)
{
  CXrFrameTimer timer;
  EXPECT_LT(timer.GetLatencyMs(), 0.0f);
  timer.Publish({START, PERIOD, 100, -1.0f});
  EXPECT_LT(timer.GetLatencyMs(), 0.0f);
}

TEST(TestXrFrameTimer, LatencyStartsAtTheFirstValueAndIsSmoothed)
{
  CXrFrameTimer timer;
  timer.Publish({START, PERIOD, 100, 10.0f});
  EXPECT_FLOAT_EQ(timer.GetLatencyMs(), 10.0f);

  timer.Publish({START + PERIOD, PERIOD, 200, 20.0f});
  EXPECT_GT(timer.GetLatencyMs(), 10.0f);
  EXPECT_LT(timer.GetLatencyMs(), 20.0f);
}

TEST(TestXrFrameTimer, LatencyBecomesUnknownAgainWhenNotMeasured)
{
  CXrFrameTimer timer;
  timer.Publish({START, PERIOD, 100, 10.0f});
  timer.Publish({START + PERIOD, PERIOD, 200, -1.0f});
  EXPECT_LT(timer.GetLatencyMs(), 0.0f);
}

TEST(TestXrFrameTimer, LatencyIsSmoothedSeparatelyForDrawnAndIdleFrames)
{
  CXrFrameTimer timer;
  EXPECT_LT(timer.GetDrawnLatencyMs(), 0.0f);
  EXPECT_LT(timer.GetIdleLatencyMs(), 0.0f);

  timer.SetFrameDrawn(true);
  timer.Publish({START, PERIOD, 100, 10.0f});
  timer.SetFrameDrawn(false);
  timer.Publish({START + PERIOD, PERIOD, 200, 20.0f});

  EXPECT_FLOAT_EQ(timer.GetDrawnLatencyMs(), 10.0f);
  EXPECT_FLOAT_EQ(timer.GetIdleLatencyMs(), 20.0f);
}

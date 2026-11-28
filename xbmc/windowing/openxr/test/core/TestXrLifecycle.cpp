/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/core/XrLifecycle.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;
using namespace std::chrono_literals;

TEST(TestXrAutoPause, PausesWhenThePictureDisappearsWhilePlaying)
{
  CXrAutoPause pause;
  EXPECT_EQ(pause.Update(true, true, false), XrPauseAction::NONE);
  EXPECT_EQ(pause.Update(false, true, false), XrPauseAction::PAUSE);
}

TEST(TestXrAutoPause, PausesOnlyOnce)
{
  CXrAutoPause pause;
  pause.Update(true, true, false);
  EXPECT_EQ(pause.Update(false, true, false), XrPauseAction::PAUSE);
  EXPECT_EQ(pause.Update(false, false, true), XrPauseAction::NONE);
  EXPECT_EQ(pause.Update(false, false, true), XrPauseAction::NONE);
}

TEST(TestXrAutoPause, ResumesWhatItPaused)
{
  CXrAutoPause pause;
  pause.Update(true, true, false);
  pause.Update(false, true, false);
  pause.Update(false, false, true);
  EXPECT_EQ(pause.Update(true, false, true), XrPauseAction::RESUME);
  EXPECT_EQ(pause.Update(true, true, false), XrPauseAction::NONE);
}

TEST(TestXrAutoPause, LeavesAlonePlaybackThatWasPausedByTheUser)
{
  CXrAutoPause pause;
  pause.Update(true, false, true);
  EXPECT_EQ(pause.Update(false, false, true), XrPauseAction::NONE);
  EXPECT_EQ(pause.Update(true, false, true), XrPauseAction::NONE);
}

TEST(TestXrAutoPause, DoesNotResumeWhatTheUserStartedInTheMeantime)
{
  CXrAutoPause pause;
  pause.Update(true, true, false);
  pause.Update(false, true, false);
  // The user resumed on the desktop while the headset was off.
  pause.Update(false, true, false);
  EXPECT_EQ(pause.Update(true, true, false), XrPauseAction::NONE);
}

TEST(TestXrAutoPause, DoesNotResumeAfterPlaybackStopped)
{
  CXrAutoPause pause;
  pause.Update(true, true, false);
  pause.Update(false, true, false);
  EXPECT_EQ(pause.Update(true, false, false), XrPauseAction::NONE);
}

TEST(TestXrAutoPause, IgnoresPlaybackStartedWhilePictureIsHidden)
{
  CXrAutoPause pause;
  pause.Update(false, false, false);
  EXPECT_EQ(pause.Update(false, true, false), XrPauseAction::NONE);
  EXPECT_EQ(pause.Update(true, true, false), XrPauseAction::NONE);
}

TEST(TestXrRecoveryPolicy, FirstAttemptIsImmediate)
{
  CXrRecoveryPolicy policy;
  EXPECT_TRUE(policy.ShouldAttempt(CXrRecoveryPolicy::Clock::now()));
}

TEST(TestXrRecoveryPolicy, DelaysDoubleAfterFailures)
{
  CXrRecoveryPolicy policy;
  const auto t0 = CXrRecoveryPolicy::Clock::time_point{} + 1h;

  policy.OnAttempt(t0, false);
  EXPECT_FALSE(policy.ShouldAttempt(t0 + 999ms));
  EXPECT_TRUE(policy.ShouldAttempt(t0 + 1000ms));

  policy.OnAttempt(t0 + 1s, false);
  EXPECT_FALSE(policy.ShouldAttempt(t0 + 1s + 1999ms));
  EXPECT_TRUE(policy.ShouldAttempt(t0 + 1s + 2000ms));

  policy.OnAttempt(t0 + 3s, false);
  EXPECT_FALSE(policy.ShouldAttempt(t0 + 3s + 3999ms));
  EXPECT_TRUE(policy.ShouldAttempt(t0 + 3s + 4000ms));
}

TEST(TestXrRecoveryPolicy, DelayIsLimited)
{
  CXrRecoveryPolicy policy;
  auto now = CXrRecoveryPolicy::Clock::time_point{} + 1h;

  for (int i = 0; i < CXrRecoveryPolicy::MAX_FAILURES - 1; ++i)
  {
    policy.OnAttempt(now, false);
    now += CXrRecoveryPolicy::MAX_DELAY;
    EXPECT_TRUE(policy.ShouldAttempt(now));
  }
}

TEST(TestXrRecoveryPolicy, GivesUpAfterTooManyFailures)
{
  CXrRecoveryPolicy policy;
  auto now = CXrRecoveryPolicy::Clock::time_point{} + 1h;

  for (int i = 0; i < CXrRecoveryPolicy::MAX_FAILURES; ++i)
  {
    EXPECT_FALSE(policy.GaveUp());
    policy.OnAttempt(now, false);
    now += 1h;
  }

  EXPECT_TRUE(policy.GaveUp());
  EXPECT_FALSE(policy.ShouldAttempt(now));
}

TEST(TestXrRecoveryPolicy, SuccessStartsOver)
{
  CXrRecoveryPolicy policy;
  const auto t0 = CXrRecoveryPolicy::Clock::time_point{} + 1h;

  policy.OnAttempt(t0, false);
  policy.OnAttempt(t0 + 1s, true);
  EXPECT_TRUE(policy.ShouldAttempt(t0 + 1s));
}

TEST(TestXrRecoveryPolicy, ResetForgetsFailures)
{
  CXrRecoveryPolicy policy;
  const auto t0 = CXrRecoveryPolicy::Clock::time_point{} + 1h;

  policy.OnAttempt(t0, false);
  policy.Reset();
  EXPECT_TRUE(policy.ShouldAttempt(t0));
}

TEST(TestXrDashboardCloser, ClosesOnlyWhileVisible)
{
  CXrDashboardCloser closer;
  const auto t0 = CXrDashboardCloser::Clock::now();
  EXPECT_FALSE(closer.Update(false, t0));
  EXPECT_TRUE(closer.Update(true, t0));
}

TEST(TestXrDashboardCloser, SpacesTheAttemptsAndStopsAfterThree)
{
  CXrDashboardCloser closer;
  const auto t0 = CXrDashboardCloser::Clock::now();
  EXPECT_TRUE(closer.Update(true, t0));
  EXPECT_FALSE(closer.Update(true, t0 + 1s));
  EXPECT_TRUE(closer.Update(true, t0 + 2s));
  EXPECT_TRUE(closer.Update(true, t0 + 4s));
  EXPECT_FALSE(closer.Update(true, t0 + 6s));
}

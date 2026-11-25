/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/XrDebugText.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

TEST(TestXrDebugText, HeadsetLineShowsRealtimeValues)
{
  XrDebugStats stats;
  stats.refreshRate = 90.0f;
  stats.latencyMs = 12.34f;
  stats.ipdMm = 63.5f;
  stats.sessionState = XR_SESSION_STATE_FOCUSED;

  EXPECT_EQ(FormatHeadsetDebugLine(stats),
            "Headset: 90.000 Hz, latency 12.3 ms, IPD 63.5 mm, session focused");
}

TEST(TestXrDebugText, HeadsetLineMarksUnknownValues)
{
  const XrDebugStats stats;
  EXPECT_EQ(FormatHeadsetDebugLine(stats), "Headset: ? Hz, latency ?, session unknown");
}

TEST(TestXrDebugText, LayerLine)
{
  XrDebugStats stats;
  stats.guiWidth = 1920;
  stats.guiHeight = 1080;
  stats.layers = 3;

  EXPECT_EQ(FormatLayerDebugLine(stats), "OpenXR: 1920x1080 per eye, 3 layers");
}

TEST(TestXrDebugText, SessionStateNames)
{
  EXPECT_STREQ(GetSessionStateName(XR_SESSION_STATE_VISIBLE), "visible");
  EXPECT_STREQ(GetSessionStateName(XR_SESSION_STATE_LOSS_PENDING), "loss pending");
  EXPECT_STREQ(GetSessionStateName(XR_SESSION_STATE_MAX_ENUM), "unknown");
}

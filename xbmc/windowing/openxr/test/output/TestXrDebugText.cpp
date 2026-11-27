/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrDebugText.h"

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

TEST(TestXrDebugText, StatsPanelShowsAllGroups)
{
  XrDebugStats stats;
  stats.runtime = "SteamVR/OpenXR 2.18.4";
  stats.system = "SteamVR/OpenXR : cv";
  stats.viewWidth = 2644;
  stats.viewHeight = 2644;
  stats.refreshRate = 90.0f;
  stats.sessionState = XR_SESSION_STATE_FOCUSED;
  stats.compositor = {89.9f, 11.1f, 22.2f};
  stats.missedFrames = 3;
  stats.render = {88.5f, 4.2f, 9.0f};
  stats.cpuPercent = 12;
  stats.guiWidth = 1920;
  stats.guiHeight = 1080;
  stats.layers = 3;

  const std::vector<std::string> lines = FormatStatsPanel(stats);
  ASSERT_EQ(lines.size(), 5u);
  EXPECT_EQ(lines[0], "Compositor: SteamVR/OpenXR 2.18.4, SteamVR/OpenXR : cv");
  EXPECT_EQ(lines[1], "Headset: 90.000 Hz, latency ?, session focused");
  EXPECT_EQ(lines[2], "Frames: 89.9/s shown, interval avg 11.1 ms max 22.2 ms, missed 3");
  EXPECT_EQ(lines[3], "Kodi: 88.5/s rendered, 4.2 ms avg 9.0 ms max, CPU 12%");
  EXPECT_EQ(lines[4], "Resolution: eye 2644x2644, interface 1920x1080, 3 layers");
}

TEST(TestXrDebugText, StatsPanelMarksUnknownValues)
{
  const std::vector<std::string> lines = FormatStatsPanel(XrDebugStats{});
  ASSERT_EQ(lines.size(), 5u);
  EXPECT_EQ(lines[0], "Compositor: ?");
  EXPECT_EQ(lines[3], "Kodi: 0.0/s rendered, 0.0 ms avg 0.0 ms max, CPU ?");
  EXPECT_EQ(lines[4], "Resolution: eye ?, interface 0x0, 0 layers");
}

TEST(TestXrDebugText, SessionStateNames)
{
  EXPECT_STREQ(GetSessionStateName(XR_SESSION_STATE_VISIBLE), "visible");
  EXPECT_STREQ(GetSessionStateName(XR_SESSION_STATE_LOSS_PENDING), "loss pending");
  EXPECT_STREQ(GetSessionStateName(XR_SESSION_STATE_MAX_ENUM), "unknown");
}

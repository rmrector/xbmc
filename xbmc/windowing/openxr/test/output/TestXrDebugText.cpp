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

TEST(TestXrDebugText, HeadsetLineShowsLatencyOfDrawnAndIdleFrames)
{
  XrDebugStats stats;
  stats.latencyMs = 12.0f;
  stats.drawnLatencyMs = 14.26f;

  EXPECT_EQ(FormatHeadsetDebugLine(stats),
            "Headset: ? Hz, latency 12.0 ms (drawn 14.3, idle ?), session unknown");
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
  stats.gpu = {88.0f, 3.2f, 5.0f};
  stats.cpuPercent = 12;
  stats.guiWidth = 1920;
  stats.guiHeight = 1080;
  stats.layers = 3;
  stats.space.floorKnown = true;
  stats.space.originAboveFloor = 1.2f;
  stats.space.headKnown = true;
  stats.space.headPosition = {0.1f, 0.4f, -0.05f};
  stats.space.headYaw = 15.0f;
  stats.space.positionTracking = XrTracking::TRACKED;
  stats.space.rotationTracking = XrTracking::ESTIMATED;
  stats.stage = {XrStageBounds::AVAILABLE, {2.4f, 2.0f}};
  stats.screenAngle = 62.4f;
  stats.layerPpd = 61.2f;
  stats.headsetPpd = 38.4f;

  const std::vector<std::string> lines = FormatStatsPanel(stats);
  ASSERT_EQ(lines.size(), STATS_PANEL_LINE_COUNT);
  EXPECT_EQ(lines[0], "Compositor: SteamVR/OpenXR 2.18.4, SteamVR/OpenXR : cv");
  EXPECT_EQ(lines[1], "Headset: 90.000 Hz, latency ?, session focused");
  EXPECT_EQ(lines[2], "Frames: 89.9/s shown, interval avg 11.1 ms max 22.2 ms, missed 3");
  EXPECT_EQ(lines[3], "Kodi: 88.5/s rendered, 4.20 ms avg 9.00 ms max, CPU 12%");
  EXPECT_EQ(lines[4], "GPU: 3.20 ms avg 5.00 ms max");
  EXPECT_EQ(lines[5], "Resolution: eye 2644x2644, interface 1920x1080, 3 layers");
  EXPECT_EQ(lines[6], "Space: head 1.60 m, origin 1.20 m above floor, stage 2.4x2.0 m");
  EXPECT_EQ(lines[7], "Head: x0.10 y0.40 z-0.05 m, yaw 15 deg, pos tracked, rot estimated");
  EXPECT_EQ(lines[8], "Screen: 62 deg wide, layer 61 ppd, headset 38 ppd");
}

TEST(TestXrDebugText, StatsPanelMarksUnknownValues)
{
  const std::vector<std::string> lines = FormatStatsPanel(XrDebugStats{});
  ASSERT_EQ(lines.size(), STATS_PANEL_LINE_COUNT);
  EXPECT_EQ(lines[0], "Compositor: ?");
  EXPECT_EQ(lines[3], "Kodi: 0.0/s rendered, 0.00 ms avg 0.00 ms max, CPU ?");
  EXPECT_EQ(lines[4], "GPU: ?");
  EXPECT_EQ(lines[5], "Resolution: eye ?, interface 0x0, 0 layers");
  EXPECT_EQ(lines[6], "Space: floor unknown, stage n/a");
  EXPECT_EQ(lines[7], "Head: ?");
  EXPECT_EQ(lines[8], "Screen: ? deg wide, layer ? ppd, headset ? ppd");
}

TEST(TestXrDebugText, SpaceLineWithoutHeadOrBounds)
{
  XrDebugStats stats;
  stats.space.floorKnown = true;
  stats.space.originAboveFloor = 1.25f;
  stats.stage.bounds = XrStageBounds::UNAVAILABLE;

  EXPECT_EQ(FormatSpaceDebugLine(stats), "Space: origin 1.25 m above floor, stage unbounded");
}

TEST(TestXrDebugText, HeadLineMarksLostTracking)
{
  XrDebugStats stats;
  stats.space.headKnown = true;

  EXPECT_EQ(FormatHeadDebugLine(stats),
            "Head: x0.00 y0.00 z0.00 m, yaw 0 deg, pos lost, rot lost");
}

TEST(TestXrDebugText, SessionStateNames)
{
  EXPECT_STREQ(GetSessionStateName(XR_SESSION_STATE_VISIBLE), "visible");
  EXPECT_STREQ(GetSessionStateName(XR_SESSION_STATE_LOSS_PENDING), "loss pending");
  EXPECT_STREQ(GetSessionStateName(XR_SESSION_STATE_MAX_ENUM), "unknown");
}

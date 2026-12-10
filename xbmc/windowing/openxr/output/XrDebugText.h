/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/output/XrSpaceMetrics.h"
#include "windowing/openxr/timing/XrRateMeter.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <openxr/openxr.h>

namespace KODI::WINDOWING::OPENXR
{

struct XrDebugStats
{
  //! Runtime name and version, e.g. "SteamVR/OpenXR 2.18.4"; empty when unknown.
  std::string runtime;
  //! Name the runtime gives the headset system; empty when unknown.
  std::string system;
  //! Size the runtime recommends for one eye's image; 0 when unknown.
  int viewWidth{0};
  int viewHeight{0};
  //! Frames handed to the compositor and the interval between their display times.
  XrRateStats compositor;
  //! Display periods the compositor went without a frame from Kodi.
  int64_t missedFrames{0};
  //! Kodi's own frames and the time each took to render, without waiting for the compositor.
  XrRateStats render;
  //! Frames whose GPU time was measured and the time the GPU took for each; rate is 0 when it is
  //! not measured.
  XrRateStats gpu;
  //! Share of the CPU Kodi uses; negative when unknown.
  int cpuPercent{-1};
  //! 0 when unknown.
  float refreshRate{0.0f};
  //! Negative when unknown.
  float latencyMs{-1.0f};
  //! Latency over frames Kodi drew and over frames it resubmitted; negative when unknown.
  float drawnLatencyMs{-1.0f};
  float idleLatencyMs{-1.0f};
  float ipdMm{0.0f};
  XrSessionState sessionState{XR_SESSION_STATE_UNKNOWN};
  int guiWidth{0};
  int guiHeight{0};
  //! Layers that were drawn in the last submitted frame.
  int layers{0};
  XrSpaceInfo space;
  XrStageInfo stage;
  //! Horizontal angle the screen covers; 0 when unknown.
  float screenAngle{0.0f};
  //! Pixels per degree at the center of the screen layer's image and of the headset; 0 when
  //! unknown.
  float layerPpd{0.0f};
  float headsetPpd{0.0f};
};

const char* GetSessionStateName(XrSessionState state);

//! The realtime headset line of the debug overlays.
std::string FormatHeadsetDebugLine(const XrDebugStats& stats);

//! The line describing what is rendered for the headset.
std::string FormatLayerDebugLine(const XrDebugStats& stats);

//! Floor, origin and head heights, and the play area.
std::string FormatSpaceDebugLine(const XrDebugStats& stats);

//! Head position relative to the origin, yaw and how well the pose is tracked.
std::string FormatHeadDebugLine(const XrDebugStats& stats);

//! Angular size of the screen and the pixel density of the screen layer against the headset's.
std::string FormatScreenDebugLine(const XrDebugStats& stats);

//! Number of lines FormatStatsPanel() returns; the panel's height follows it.
constexpr size_t STATS_PANEL_LINE_COUNT = 9;

//! The lines of the statistics panel: compositor, headset, frames, Kodi, GPU, resolution, space,
//! head and screen.
std::vector<std::string> FormatStatsPanel(const XrDebugStats& stats);

} // namespace KODI::WINDOWING::OPENXR

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrDebugText.h"

#include "utils/StringUtils.h"

#include <utility>

namespace KODI::WINDOWING::OPENXR
{

const char* GetSessionStateName(XrSessionState state)
{
  switch (state)
  {
    case XR_SESSION_STATE_IDLE:
      return "idle";
    case XR_SESSION_STATE_READY:
      return "ready";
    case XR_SESSION_STATE_SYNCHRONIZED:
      return "synchronized";
    case XR_SESSION_STATE_VISIBLE:
      return "visible";
    case XR_SESSION_STATE_FOCUSED:
      return "focused";
    case XR_SESSION_STATE_STOPPING:
      return "stopping";
    case XR_SESSION_STATE_LOSS_PENDING:
      return "loss pending";
    case XR_SESSION_STATE_EXITING:
      return "exiting";
    default:
      return "unknown";
  }
}

std::string FormatHeadsetDebugLine(const XrDebugStats& stats)
{
  std::string line = "Headset: ";
  line += stats.refreshRate > 0.0f ? StringUtils::Format("{:.3f} Hz", stats.refreshRate)
                                   : std::string("? Hz");
  line += stats.latencyMs >= 0.0f ? StringUtils::Format(", latency {:.1f} ms", stats.latencyMs)
                                  : std::string(", latency ?");
  if (stats.ipdMm > 0.0f)
    line += StringUtils::Format(", IPD {:.1f} mm", stats.ipdMm);
  line += StringUtils::Format(", session {}", GetSessionStateName(stats.sessionState));
  return line;
}

std::string FormatLayerDebugLine(const XrDebugStats& stats)
{
  return StringUtils::Format("OpenXR: {}x{} per eye, {} layers", stats.guiWidth, stats.guiHeight,
                             stats.layers);
}

std::vector<std::string> FormatStatsPanel(const XrDebugStats& stats)
{
  std::vector<std::string> lines;

  std::string compositor = "Compositor: ";
  compositor += stats.runtime.empty() ? std::string("?") : stats.runtime;
  if (!stats.system.empty())
    compositor += ", " + stats.system;
  lines.emplace_back(std::move(compositor));

  lines.emplace_back(FormatHeadsetDebugLine(stats));

  lines.emplace_back(StringUtils::Format(
      "Frames: {:.1f}/s shown, interval avg {:.1f} ms max {:.1f} ms, missed {}",
      stats.compositor.rate, stats.compositor.averageMs, stats.compositor.maxMs,
      stats.missedFrames));

  std::string kodi = StringUtils::Format("Kodi: {:.1f}/s rendered, {:.1f} ms avg {:.1f} ms max",
                                         stats.render.rate, stats.render.averageMs,
                                         stats.render.maxMs);
  kodi += stats.cpuPercent >= 0 ? StringUtils::Format(", CPU {}%", stats.cpuPercent)
                                : std::string(", CPU ?");
  lines.emplace_back(std::move(kodi));

  std::string resolution = "Resolution: ";
  resolution += stats.viewWidth > 0 ? StringUtils::Format("eye {}x{}", stats.viewWidth,
                                                          stats.viewHeight)
                                    : std::string("eye ?");
  resolution += StringUtils::Format(", interface {}x{}, {} layers", stats.guiWidth,
                                    stats.guiHeight, stats.layers);
  lines.emplace_back(std::move(resolution));

  return lines;
}

} // namespace KODI::WINDOWING::OPENXR

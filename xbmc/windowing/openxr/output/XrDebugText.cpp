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
  if (stats.drawnLatencyMs >= 0.0f || stats.idleLatencyMs >= 0.0f)
  {
    line += StringUtils::Format(
        " (drawn {}, idle {})",
        stats.drawnLatencyMs >= 0.0f ? StringUtils::Format("{:.1f}", stats.drawnLatencyMs)
                                     : std::string("?"),
        stats.idleLatencyMs >= 0.0f ? StringUtils::Format("{:.1f}", stats.idleLatencyMs)
                                    : std::string("?"));
  }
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

namespace
{
const char* GetTrackingName(XrTracking tracking)
{
  switch (tracking)
  {
    case XrTracking::TRACKED:
      return "tracked";
    case XrTracking::ESTIMATED:
      return "estimated";
    default:
      return "lost";
  }
}
} // namespace

std::string FormatSpaceDebugLine(const XrDebugStats& stats)
{
  std::string line = "Space: ";
  if (!stats.space.floorKnown)
    line += "floor unknown";
  else if (stats.space.headKnown)
    line += StringUtils::Format("head {:.2f} m, origin {:.2f} m above floor",
                                stats.space.headPosition.y + stats.space.originAboveFloor,
                                stats.space.originAboveFloor);
  else
    line += StringUtils::Format("origin {:.2f} m above floor", stats.space.originAboveFloor);

  switch (stats.stage.bounds)
  {
    case XrStageBounds::AVAILABLE:
      line += StringUtils::Format(", stage {:.1f}x{:.1f} m", stats.stage.size.width,
                                  stats.stage.size.height);
      break;
    case XrStageBounds::UNAVAILABLE:
      line += ", stage unbounded";
      break;
    default:
      line += ", stage n/a";
      break;
  }
  return line;
}

std::string FormatHeadDebugLine(const XrDebugStats& stats)
{
  if (!stats.space.headKnown)
    return "Head: ?";

  const XrSpaceInfo& space = stats.space;
  return StringUtils::Format("Head: x{:.2f} y{:.2f} z{:.2f} m, yaw {:.0f} deg, pos {}, rot {}",
                             space.headPosition.x, space.headPosition.y, space.headPosition.z,
                             space.headYaw, GetTrackingName(space.positionTracking),
                             GetTrackingName(space.rotationTracking));
}

std::string FormatScreenDebugLine(const XrDebugStats& stats)
{
  std::string line = "Screen: ";
  line += stats.screenAngle > 0.0f ? StringUtils::Format("{:.0f} deg wide", stats.screenAngle)
                                   : std::string("? deg wide");
  line += stats.layerPpd > 0.0f ? StringUtils::Format(", layer {:.0f} ppd", stats.layerPpd)
                                : std::string(", layer ? ppd");
  line += stats.headsetPpd > 0.0f ? StringUtils::Format(", headset {:.0f} ppd", stats.headsetPpd)
                                  : std::string(", headset ? ppd");
  return line;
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

  std::string kodi = StringUtils::Format("Kodi: {:.1f}/s rendered, {:.2f} ms avg {:.2f} ms max",
                                         stats.render.rate, stats.render.averageMs,
                                         stats.render.maxMs);
  kodi += stats.cpuPercent >= 0 ? StringUtils::Format(", CPU {}%", stats.cpuPercent)
                                : std::string(", CPU ?");
  lines.emplace_back(std::move(kodi));

  lines.emplace_back(stats.gpu.rate > 0.0f
                         ? StringUtils::Format("GPU: {:.2f} ms avg {:.2f} ms max", stats.gpu.averageMs,
                                               stats.gpu.maxMs)
                         : std::string("GPU: ?"));

  std::string resolution = "Resolution: ";
  resolution += stats.viewWidth > 0 ? StringUtils::Format("eye {}x{}", stats.viewWidth,
                                                          stats.viewHeight)
                                    : std::string("eye ?");
  resolution += StringUtils::Format(", interface {}x{}, {} layers", stats.guiWidth,
                                    stats.guiHeight, stats.layers);
  lines.emplace_back(std::move(resolution));

  lines.emplace_back(FormatSpaceDebugLine(stats));
  lines.emplace_back(FormatHeadDebugLine(stats));
  lines.emplace_back(FormatScreenDebugLine(stats));

  return lines;
}

} // namespace KODI::WINDOWING::OPENXR

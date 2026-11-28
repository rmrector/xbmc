/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrBackendCore.h"

#include "ServiceBroker.h"
#include "application/ApplicationComponents.h"
#include "application/ApplicationPlayer.h"
#include "messaging/ApplicationMessenger.h"
#include "peripherals/Peripherals.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/CPUInfo.h"
#include "utils/log.h"
#include "windowing/openxr/core/XrSteamVr.h"
#include "windowing/openxr/input/PeripheralBusOpenXR.h"
#include "windowing/openxr/output/XrDebugText.h"
#include "windowing/openxr/overlays/stats/XrStatsOverlay.h"
#include "windowing/openxr/timing/VideoSyncOpenXR.h"

namespace KODI::WINDOWING::OPENXR
{

namespace
{
std::shared_ptr<PERIPHERALS::CPeripheralBusOpenXR> GetGamepadBus()
{
  return std::static_pointer_cast<PERIPHERALS::CPeripheralBusOpenXR>(
      CServiceBroker::GetPeripherals().GetBusByType(PERIPHERALS::PERIPHERAL_BUS_OPENXR));
}
} // namespace

CXrBackendCore::CXrBackendCore()
{
  m_overlays.Add(std::make_unique<CXrStatsOverlay>());
}

void CXrBackendCore::Attach(CXrOutput& output)
{
  m_overlays.ForEach([&output](const IXrOverlay& overlay)
                     { output.SetOverlay(overlay.Layer(), overlay.Placer(), overlay.Size()); });
  output.SetFrameCallback([timer = m_frameTimer](const XrFrameSample& sample)
                          { timer->Publish(sample); });
  output.SetInputCallback(
      [](const XrGamepadState& state)
      {
        if (const auto bus = GetGamepadBus())
          bus->Update(state);
      });
}

void CXrBackendCore::WaitForSessionRunning(CXrOutput& output)
{
  using namespace std::chrono_literals;
  constexpr auto READY_TIMEOUT = 2s;

  // The splash is rendered right after the window is created and must reach the headset.
  const auto deadline = std::chrono::steady_clock::now() + READY_TIMEOUT;
  while (!output.IsRunning() && std::chrono::steady_clock::now() < deadline)
  {
    output.ProcessEvents();
    std::this_thread::sleep_for(10ms);
  }
}

void CXrBackendCore::StartKeepAlive(CXrOutput& output)
{
  StopKeepAlive();
  m_stopKeepAlive = false;
  m_keepAlive = std::thread([this, &output] { KeepAliveLoop(output); });
}

void CXrBackendCore::StopKeepAlive()
{
  m_stopKeepAlive = true;
  if (m_keepAlive.joinable())
    m_keepAlive.join();
}

void CXrBackendCore::KeepAliveLoop(CXrOutput& output)
{
  using namespace std::chrono_literals;
  // Longer than any frame interval, shorter than the runtime's hang detection.
  constexpr auto IDLE_THRESHOLD = 200ms;

  while (!m_stopKeepAlive)
  {
    std::this_thread::sleep_for(50ms);

    std::unique_lock lock(m_mutex);
    if (m_frameInProgress || std::chrono::steady_clock::now() - m_lastPresent < IDLE_THRESHOLD)
      continue;

    output.KeepAlive();
    UpdateDashboard(output);
  }
}

void CXrBackendCore::OnFrameBegin()
{
  std::unique_lock lock(m_mutex);
  m_frameInProgress = true;
  m_frameBegin = std::chrono::steady_clock::now();
}

std::unique_lock<std::mutex> CXrBackendCore::OnPresent()
{
  std::unique_lock lock(m_mutex);
  m_frameInProgress = false;
  m_lastPresent = std::chrono::steady_clock::now();

  using FloatMs = std::chrono::duration<float, std::milli>;
  m_render.Add(std::chrono::duration_cast<std::chrono::nanoseconds>(m_lastPresent.time_since_epoch())
                   .count(),
               std::chrono::duration_cast<FloatMs>(m_lastPresent - m_frameBegin).count());
  return lock;
}

void CXrBackendCore::AddGpuTimes(const std::vector<float>& frameMs)
{
  const auto now = std::chrono::steady_clock::now().time_since_epoch();
  const int64_t nowNs = std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
  for (const float ms : frameMs)
    m_gpu.Add(nowNs, ms);
}

void CXrBackendCore::SetGamepadActive(bool active)
{
  if (m_gamepadActive == active)
    return;

  // The peripheral busses are created after the window, so retry until the bus exists.
  if (const auto bus = GetGamepadBus())
  {
    bus->SetActive(active);
    m_gamepadActive = active;
  }
}

void CXrBackendCore::UpdatePlacement(CXrOutput& output)
{
  const auto settingsComponent = CServiceBroker::GetSettingsComponent();
  if (!settingsComponent)
    return;

  const auto settings = settingsComponent->GetSettings();
  constexpr float METERS_PER_CM = 0.01f;
  constexpr float FRACTION_PER_PERCENT = 0.01f;
  const auto lengthMeters = [&settings](const char* id)
  { return static_cast<float>(settings->GetInt(id)) * METERS_PER_CM; };
  const auto fraction = [&settings](const char* id)
  { return static_cast<float>(settings->GetInt(id)) * FRACTION_PER_PERCENT; };

  XrPlacement placement;
  placement.screenWidth = lengthMeters(CSettings::SETTING_VIDEOSCREEN_XRSCREENWIDTH);
  placement.screenDistance = lengthMeters(CSettings::SETTING_VIDEOSCREEN_XRSCREENDISTANCE);
  placement.layerOffsets = {lengthMeters(CSettings::SETTING_VIDEOSCREEN_XRSUBTITLEOFFSET),
                            lengthMeters(CSettings::SETTING_VIDEOSCREEN_XRGUIOFFSET)};
  placement.statsWidth = lengthMeters(CSettings::SETTING_VIDEOSCREEN_XRSTATSWIDTH);
  placement.depthComfort = fraction(CSettings::SETTING_VIDEOSCREEN_XRDEPTHSTRENGTH);
  output.SetPlacement(placement);
}

void CXrBackendCore::UpdateAutoPause(const CXrOutput& output)
{
  const auto appPlayer = CServiceBroker::GetAppComponents().GetComponent<CApplicationPlayer>();
  if (!appPlayer)
    return;

  const bool paused = appPlayer->IsPausedPlayback();
  const bool playing = appPlayer->IsPlayingVideo() && !paused;
  switch (m_autoPause.Update(output.IsVisible(), playing, paused))
  {
    case XrPauseAction::PAUSE:
      CLog::Log(LOGINFO, "OpenXR: picture not visible, pausing playback");
      CServiceBroker::GetAppMessenger()->PostMsg(TMSG_MEDIA_PAUSE_IF_PLAYING);
      break;
    case XrPauseAction::RESUME:
      CLog::Log(LOGINFO, "OpenXR: picture visible again, resuming playback");
      CServiceBroker::GetAppMessenger()->PostMsg(TMSG_MEDIA_UNPAUSE);
      break;
    case XrPauseAction::NONE:
      break;
  }
}

void CXrBackendCore::UpdateDashboard(const CXrOutput& output)
{
  if (!STEAMVR::IsSteamVrRuntime(output.GetRuntimeName()))
    return;

  std::lock_guard lock(m_dashboardMutex);
  if (m_dashboard.Update(output.IsVisible(), CXrDashboardCloser::Clock::now()))
  {
    CLog::Log(LOGINFO, "OpenXR: closing the SteamVR dashboard (session {})",
              output.IsFocused() ? "focused" : "visible");
    STEAMVR::HideDashboard();
  }
}

bool CXrBackendCore::TryRecover(const std::function<bool()>& recover)
{
  const auto now = CXrRecoveryPolicy::Clock::now();
  if (!m_recovery.ShouldAttempt(now))
    return false;

  CLog::Log(LOGINFO, "OpenXR: trying to restore the session");
  const bool recovered = recover();
  m_recovery.OnAttempt(now, recovered);
  if (recovered)
    m_recovery.Reset();
  else if (m_recovery.GaveUp())
    CLog::Log(LOGERROR, "OpenXR: unable to restore the session, using the desktop window");
  return recovered;
}

std::unique_ptr<CVideoSync> CXrBackendCore::CreateVideoSync(CVideoReferenceClock* clock)
{
  return std::make_unique<CVideoSyncOpenXR>(clock, m_frameTimer);
}

XrDebugStats CXrBackendCore::CollectDebugStats(const CXrOutput& output) const
{
  XrDebugStats stats = output.GetDebugStats();
  stats.refreshRate = m_frameTimer->GetFps();
  stats.latencyMs = m_frameTimer->GetLatencyMs();
  stats.compositor = m_frameTimer->GetFrameStats();
  stats.missedFrames = m_frameTimer->GetMissedFrames();

  const auto now = std::chrono::steady_clock::now().time_since_epoch();
  const int64_t nowNs = std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
  stats.render = m_render.Get(nowNs);
  stats.gpu = m_gpu.Get(nowNs);
  if (const auto cpuInfo = CServiceBroker::GetCPUInfo())
    stats.cpuPercent = cpuInfo->GetUsedPercentage();
  return stats;
}

XrDebugStats CXrBackendCore::GetDebugStats(const CXrOutput& output)
{
  std::unique_lock lock(m_mutex);
  return CollectDebugStats(output);
}

void CXrBackendCore::RenderOverlays(const CXrOutput& output, const XrBeginOverlay& begin)
{
  XrOverlayFrame frame;
  frame.stats = [this, &output] { return CollectDebugStats(output); };
  m_overlays.Render(begin, frame);
}

DEBUG_INFO_RENDER CXrBackendCore::GetDebugInfo(const CXrOutput& output)
{
  const XrDebugStats stats = GetDebugStats(output);
  DEBUG_INFO_RENDER info;
  info.renderFlags = FormatLayerDebugLine(stats);
  info.videoOutput = FormatHeadsetDebugLine(stats);
  return info;
}

} // namespace KODI::WINDOWING::OPENXR

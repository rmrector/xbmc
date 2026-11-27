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
#include "guilib/GUITexture.h"
#include "messaging/ApplicationMessenger.h"
#include "peripherals/Peripherals.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/CPUInfo.h"
#include "utils/log.h"
#include "windowing/openxr/input/PeripheralBusOpenXR.h"
#include "windowing/openxr/output/XrDebugText.h"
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

void CXrBackendCore::Attach(CXrOutput& output)
{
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
  placement.statsDistance = lengthMeters(CSettings::SETTING_VIDEOSCREEN_XRSTATSDISTANCE);
  placement.statsTilt = static_cast<float>(settings->GetInt(CSettings::SETTING_VIDEOSCREEN_XRSTATSTILT));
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
  stats.render = m_render.Get(std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
  if (const auto cpuInfo = CServiceBroker::GetCPUInfo())
    stats.cpuPercent = cpuInfo->GetUsedPercentage();
  return stats;
}

XrDebugStats CXrBackendCore::GetDebugStats(const CXrOutput& output)
{
  std::unique_lock lock(m_mutex);
  return CollectDebugStats(output);
}

bool CXrBackendCore::IsStatsPanelDue()
{
  using namespace std::chrono_literals;
  const auto now = std::chrono::steady_clock::now();
  if (now - m_lastStatsPanel < 250ms)
    return false;

  m_lastStatsPanel = now;
  return true;
}

std::vector<std::string> CXrBackendCore::GetStatsPanelLines(const CXrOutput& output)
{
  return FormatStatsPanel(CollectDebugStats(output));
}

void CXrBackendCore::DrawStatsBorder(int width, int height)
{
  constexpr KODI::UTILS::COLOR::Color BORDER_COLOR = 0x66FFFFFF;
  constexpr float THICKNESS = 2.0f;

  const XrRect2Di strip = ComputeStatsImageRect(width, height, false);
  const float x0 = static_cast<float>(strip.offset.x);
  const float y0 = static_cast<float>(strip.offset.y);
  const float x1 = x0 + static_cast<float>(strip.extent.width);
  const float y1 = y0 + static_cast<float>(strip.extent.height);

  CGUITexture::DrawQuad(CRect(x0, y0, x1, y0 + THICKNESS), BORDER_COLOR);
  CGUITexture::DrawQuad(CRect(x0, y1 - THICKNESS, x1, y1), BORDER_COLOR);
  CGUITexture::DrawQuad(CRect(x0, y0, x0 + THICKNESS, y1), BORDER_COLOR);
  CGUITexture::DrawQuad(CRect(x1 - THICKNESS, y0, x1, y1), BORDER_COLOR);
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

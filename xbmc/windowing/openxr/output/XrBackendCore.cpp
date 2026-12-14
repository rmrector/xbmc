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
#include "cores/IPlayer.h"
#include "cores/VideoPlayer/Interface/StreamInfo.h"
#include "messaging/ApplicationMessenger.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindowManager.h"
#include "peripherals/Peripherals.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/CPUInfo.h"
#include "utils/log.h"
#include "windowing/GraphicContext.h"
#include "windowing/WinSystem.h"
#include "windowing/openxr/core/XrSteamVr.h"
#include "windowing/openxr/input/PeripheralBusOpenXR.h"
#include "windowing/openxr/output/XrDebugText.h"
#include "windowing/openxr/overlays/actions/XrActionPanelOverlay.h"
#include "windowing/openxr/overlays/background/XrBackgroundOverlay.h"
#include "windowing/openxr/overlays/controls/XrControlsPanelOverlay.h"
#include "windowing/openxr/overlays/stats/XrStatsOverlay.h"
#include "windowing/openxr/timing/VideoSyncOpenXR.h"

#include <algorithm>
#include <cmath>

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
  m_overlays.Add(std::make_unique<CXrBackgroundOverlay>(m_placement));
  m_overlays.Add(std::make_unique<CXrStatsOverlay>());
  auto actionPanel = std::make_unique<CXrActionPanelOverlay>();
  m_actionPanel = actionPanel.get();
  m_overlays.Add(std::move(actionPanel));
  auto controlsPanel = std::make_unique<CXrControlsPanelOverlay>();
  m_controlsPanel = controlsPanel.get();
  m_overlays.Add(std::move(controlsPanel));
}

CXrBackendCore::~CXrBackendCore()
{
  StopKeepAlive();
  STEAMVR::RestorePreferredRefreshRate();
}

void CXrBackendCore::Attach(CXrOutput& output)
{
  m_overlays.ForEach([&output](const IXrOverlay& overlay)
                     { output.SetOverlay(overlay.Layer(), overlay.Placer(),
                                         [&overlay] { return overlay.Size(); }); });
  output.SetFrameCallback([timer = m_frameTimer](const XrFrameSample& sample)
                          { timer->Publish(sample); });
  output.SetInputCallback(
      [this, &output](const XrGamepadState& state, const XrControllerPointers& pointers)
      {
        const XrHapticSink haptics = [&output](XrHand hand, const XrHapticPulse& pulse)
        { output.Pulse(hand, pulse); };
        if (const auto bus = GetGamepadBus())
          bus->Update(m_controlsPanel->Process(
              m_actionPanel->Process(state, pointers, m_placement, haptics), pointers, m_placement,
              haptics));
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
  const auto settingsComponent = CServiceBroker::GetSettingsComponent();
  if (settingsComponent &&
      !settingsComponent->GetSettings()->GetBool(CSettings::SETTING_VIDEOSCREEN_XRKEEPALIVE))
    return;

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

std::unique_lock<std::mutex> CXrBackendCore::OnPresent(bool drawn)
{
  std::unique_lock lock(m_mutex);
  m_frameInProgress = false;
  m_lastPresent = std::chrono::steady_clock::now();

  if (drawn)
  {
    m_idleGate.OnDrawn(m_lastPresent);


    using FloatMs = std::chrono::duration<float, std::milli>;
    m_render.Add(
        std::chrono::duration_cast<std::chrono::nanoseconds>(m_lastPresent.time_since_epoch())
            .count(),
        std::chrono::duration_cast<FloatMs>(m_lastPresent - m_frameBegin).count());
  }
  return lock;
}

bool CXrBackendCore::KeepsLastFrame(const CXrOutput& output) const
{
  return m_available && output.IsRunning();
}

bool CXrBackendCore::CanPresentUnchanged(const CXrOutput& output)
{
  if (!KeepsLastFrame(output))
  {
    m_idleGate.Invalidate();
    return false;
  }

  const auto settingsComponent = CServiceBroker::GetSettingsComponent();
  if (settingsComponent &&
      !settingsComponent->GetSettings()->GetBool(CSettings::SETTING_VIDEOSCREEN_XRSKIPIDLE))
    return false;

  // Skipped frames let the GPU clock down between pictures, and a picture drawn after that can
  // reach the compositor late.
  const auto appPlayer = CServiceBroker::GetAppComponents().GetComponent<CApplicationPlayer>();
  if (appPlayer && appPlayer->IsPlayingVideo() && !appPlayer->IsPausedPlayback())
    return false;

  const auto gui = CServiceBroker::GetGUI();
  if (!gui)
    return false;

  XrFrameDemand demand;
  demand.guiDirty = gui->GetWindowManager().HasDirtyRegions();
  demand.videoFrameDue = CServiceBroker::GetWinSystem()->GetGfxContext().VideoFrameDue();
  demand.overlayDue = m_overlays.NeedsFrame();
  return m_idleGate.ShouldSkip(demand, std::chrono::steady_clock::now());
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
  placement.screenPitch = static_cast<float>(settings->GetInt(CSettings::SETTING_VIDEOSCREEN_XRSCREENPITCH));
  placement.curvature = fraction(CSettings::SETTING_VIDEOSCREEN_XRCURVATURE);
  placement.layerOffsets = {lengthMeters(CSettings::SETTING_VIDEOSCREEN_XRSUBTITLEOFFSET),
                            lengthMeters(CSettings::SETTING_VIDEOSCREEN_XRGUIOFFSET)};
  placement.statsWidth = lengthMeters(CSettings::SETTING_VIDEOSCREEN_XRSTATSWIDTH);
  placement.actionsWidth = lengthMeters(CSettings::SETTING_VIDEOSCREEN_XRACTIONSWIDTH);
  placement.controlsWidth = placement.actionsWidth;
  placement.statsMount =
      MountFromSetting(settings->GetInt(CSettings::SETTING_VIDEOSCREEN_XRSTATSPOSE), placement.statsMount);
  placement.actionsMount = MountFromSetting(
      settings->GetInt(CSettings::SETTING_VIDEOSCREEN_XRACTIONSPOSE), placement.actionsMount);
  placement.controlsMount = MountFromSetting(
      settings->GetInt(CSettings::SETTING_VIDEOSCREEN_XRCONTROLSPOSE), placement.controlsMount);
  placement.haptics = {fraction(CSettings::SETTING_VIDEOSCREEN_XRHAPTICS),
                       fraction(CSettings::SETTING_VIDEOSCREEN_XRHAPTICDURATION),
                       settings->GetBool(CSettings::SETTING_VIDEOSCREEN_XRHAPTICHOVER)};
  placement.visibilityTurn = fraction(CSettings::SETTING_VIDEOSCREEN_XRPANELVISIBILITY);
  placement.depthComfort = fraction(CSettings::SETTING_VIDEOSCREEN_XRDEPTHSTRENGTH);
  if (output.SupportsAlphaBlend())
  {
    placement.passthrough = settings->GetBool(CSettings::SETTING_VIDEOSCREEN_XRPASSTHROUGH);
    placement.dimming = fraction(CSettings::SETTING_VIDEOSCREEN_XRDIMMING);
  }
  m_placement = placement;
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

void CXrBackendCore::UpdateRefreshRate(CXrOutput& output)
{
  const std::vector<float>& rates = output.GetSupportedRefreshRates();
  const bool steamVr = STEAMVR::IsSteamVrRuntime(output.GetRuntimeName());
  if ((rates.empty() && !steamVr) || !output.IsRunning())
    return;

  const auto settingsComponent = CServiceBroker::GetSettingsComponent();
  const auto appPlayer = CServiceBroker::GetAppComponents().GetComponent<CApplicationPlayer>();
  if (!settingsComponent || !appPlayer)
    return;

  const int adjust =
      settingsComponent->GetSettings()->GetInt(CSettings::SETTING_VIDEOPLAYER_ADJUSTREFRESHRATE);

  // A new rate is chosen for video shown full screen; leaving full screen keeps it until the
  // video stops.
  const bool playing = appPlayer->IsPlayingVideo();
  float contentFps = 0.0f;
  if (adjust != ADJUST_REFRESHRATE_OFF && playing &&
      CServiceBroker::GetWinSystem()->GetGfxContext().IsFullScreenVideo())
  {
    VideoStreamInfo info;
    appPlayer->GetVideoStreamInfo(CURRENT_STREAM, info);
    if (info.fpsScale > 0)
      contentFps = static_cast<float>(info.fpsRate) / static_cast<float>(info.fpsScale);
  }

  // SteamVR may list only the current rate through XR_FB_display_refresh_rate and refuse requests;
  // its own setting can then set the others.
  std::vector<float> candidates = rates;
  if (steamVr)
  {
    for (const float rate : STEAMVR::PreferredRefreshRates())
    {
      if (std::ranges::none_of(candidates, [rate](float known) { return known == rate; }))
        candidates.push_back(rate);
    }
  }

  const float uiRate = NearestSupportedRate(
      static_cast<float>(
          settingsComponent->GetSettings()->GetInt(CSettings::SETTING_VIDEOSCREEN_XRUIRATE)),
      candidates);

  const auto request = m_refreshRate.Update(
      contentFps, !playing && adjust != ADJUST_REFRESHRATE_ON_START, candidates, uiRate);
  if (!request)
    return;

  const bool offered = std::ranges::any_of(
      rates, [&request](float rate) { return std::fabs(rate - *request) < 0.5f; });
  if (offered && output.RequestRefreshRate(*request))
    return;

  if (steamVr && *request > 0.0f)
  {
    CLog::Log(LOGINFO, "OpenXR: display rate {:.1f} Hz through SteamVR's setting", *request);
    STEAMVR::SetPreferredRefreshRate(*request);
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
  {
    m_recovery.Reset();
    m_idleGate.Invalidate();
    m_refreshRate.Reset();
  }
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
  m_overlays.ForEach([&output](IXrOverlay& overlay)
                     { overlay.SetOpacity(output.GetOverlayOpacity(overlay.Layer())); });
  m_overlays.Render(begin, frame);
}

} // namespace KODI::WINDOWING::OPENXR

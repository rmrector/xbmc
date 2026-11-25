/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "WinSystemOpenXR.h"

#include "PeripheralBusOpenXR.h"
#include "ServiceBroker.h"
#include "VideoSyncOpenXR.h"
#include "XrDebugText.h"
#include "application/ApplicationComponents.h"
#include "cores/VideoPlayer/VideoRenderers/DebugInfo.h"
#include "application/ApplicationPlayer.h"
#include "guilib/GUITextureD3D.h"
#include "messaging/ApplicationMessenger.h"
#include "peripherals/Peripherals.h"
#include "resources/LocalizeStrings.h"
#include "resources/ResourcesComponent.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/log.h"
#include "windowing/GraphicContext.h"
#include "windowing/WindowSystemFactory.h"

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

void CWinSystemOpenXR::SetGamepadActive(bool active)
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

void CWinSystemOpenXR::Register()
{
  CWindowSystemFactory::RegisterWindowSystem(CreateWinSystem, "openxr");
}

std::unique_ptr<CWinSystemBase> CWinSystemOpenXR::CreateWinSystem()
{
  return std::make_unique<CWinSystemOpenXR>();
}

bool CWinSystemOpenXR::CreateNewWindow(const std::string& name,
                                       bool fullScreen,
                                       RESOLUTION_INFO& res)
{
  m_xrAvailable = m_xr.Initialize(m_adapterLuid);
  if (m_xrAvailable)
  {
    m_deviceResources = DX::DeviceResources::Get();
    m_xrAvailable = m_deviceResources->LockAdapter(m_adapterLuid);
    if (!m_xrAvailable)
      CLog::Log(LOGERROR, "OpenXR: the adapter required by the runtime was not found");
  }
  if (!m_xrAvailable)
    CLog::Log(LOGWARNING, "OpenXR: unavailable, using the desktop window");

  if (!CWinSystemWin32DX::CreateNewWindow(name, fullScreen, res))
    return false;

  if (m_xrAvailable && !m_xr.CreateSession(m_deviceResources->GetD3DDevice()))
    m_xrAvailable = false;

  m_xr.SetFrameCallback([timer = m_frameTimer](const XrFrameSample& sample)
                        { timer->Publish(sample); });
  m_xr.SetInputCallback(
      [](const XrGamepadState& state)
      {
        if (const auto bus = GetGamepadBus())
          bus->Update(state);
      });

  if (m_xrAvailable)
  {
    WaitForSessionRunning();
    m_keepAlive = std::jthread([this](std::stop_token stop) { KeepAliveLoop(stop); });
  }

  return true;
}

void CWinSystemOpenXR::WaitForSessionRunning()
{
  using namespace std::chrono_literals;
  constexpr auto READY_TIMEOUT = 2s;

  // The splash is rendered right after the window is created and must reach the headset.
  const auto deadline = std::chrono::steady_clock::now() + READY_TIMEOUT;
  while (!m_xr.IsRunning() && std::chrono::steady_clock::now() < deadline)
  {
    m_xr.ProcessEvents();
    std::this_thread::sleep_for(10ms);
  }
}

void CWinSystemOpenXR::KeepAliveLoop(std::stop_token stop)
{
  using namespace std::chrono_literals;
  // Longer than any frame interval, shorter than the runtime's hang detection.
  constexpr auto IDLE_THRESHOLD = 200ms;

  while (!stop.stop_requested())
  {
    std::this_thread::sleep_for(50ms);

    std::unique_lock lock(m_xrMutex);
    if (m_frameInProgress ||
        std::chrono::steady_clock::now() - m_lastPresent < IDLE_THRESHOLD)
      continue;

    m_xr.KeepAlive();
  }
}

bool CWinSystemOpenXR::DestroyRenderSystem()
{
  // The keep-alive thread keeps showing this until the session is destroyed with the window
  // system, so the headset isn't left in empty space while the rest of Kodi shuts down.
  if (m_xrAvailable && m_xr.IsRunning())
  {
    ShowSplash(CServiceBroker::GetResourcesComponent().GetLocalizeStrings().Get(13005));
  }

  SetGamepadActive(false);
  m_xrAvailable = false;
  return CWinSystemWin32DX::DestroyRenderSystem();
}

bool CWinSystemOpenXR::DestroyWindowSystem()
{
  m_keepAlive = {};
  m_xr.Shutdown();
  return CWinSystemWin32DX::DestroyWindowSystem();
}

bool CWinSystemOpenXR::BeginRender()
{
  if (!CWinSystemWin32DX::BeginRender())
    return false;

  m_xrAttached = false;
  m_eye = 0;
  m_currentLayer = XrLayerKind::GUI;
  m_targets = {};
  m_used = {};
  if (!m_xrAvailable)
    return true;

  std::unique_lock lock(m_xrMutex);
  m_frameInProgress = true;
  if (!m_xr.IsRunning())
    return true;

  m_xrAttached = AttachLayer(XrLayerKind::GUI);
  return true;
}

bool CWinSystemOpenXR::AttachLayer(XrLayerKind kind)
{
  const auto index = static_cast<size_t>(kind);
  Target& target = m_targets[index][m_eye];
  if (!target.texture)
  {
    const auto size = m_deviceResources->GetOutputSize();
    if (!m_xr.AcquireImage(kind, m_eye, static_cast<int>(std::lround(size.Width)),
                           static_cast<int>(std::lround(size.Height)), target.texture,
                           target.viewFormat))
    {
      target = {};
      return false;
    }
  }

  if (!m_deviceResources->AttachExternalBackBuffer(target.texture, target.viewFormat))
    return false;

  m_used[index][m_eye] = true;
  return true;
}

void CWinSystemOpenXR::SetStereoMode(RenderStereoMode mode, RenderStereoView view)
{
  CWinSystemWin32DX::SetStereoMode(mode, view);

  if (mode != RenderStereoMode::SEPARATE_EYES || view == RenderStereoView::OFF || !m_xrAttached)
    return;

  // Each eye has its own images, so the GUI pass of an eye starts on its GUI image.
  m_eye = view == RenderStereoView::RIGHT ? 1 : 0;
  m_currentLayer = XrLayerKind::GUI;
  AttachLayer(XrLayerKind::GUI);
}

float CWinSystemOpenXR::GetSeparateEyesShift(float factor)
{
  return m_xr.GetGuiShiftPixels(factor,
                                static_cast<int>(std::lround(m_deviceResources->GetOutputSize().Width)));
}

int CWinSystemOpenXR::GetBufferAge()
{
  return m_xrAttached ? 0 : CWinSystemWin32DX::GetBufferAge();
}

void CWinSystemOpenXR::SetRenderLayer(RenderLayer layer, const CRect& videoRect)
{
  if (!m_xrAttached)
    return;

  XrLayerKind kind{XrLayerKind::GUI};
  switch (layer)
  {
    case RenderLayer::VIDEO:
      kind = XrLayerKind::VIDEO;
      break;
    case RenderLayer::SUBTITLES:
      kind = XrLayerKind::SUBTITLES;
      break;
    case RenderLayer::DEBUG_OVERLAY:
      kind = XrLayerKind::DEBUG_PANEL;
      break;
    case RenderLayer::GUI:
      break;
  }

  const XrLayerKind previous = m_currentLayer;
  if (!AttachLayer(kind))
    return;
  m_currentLayer = kind;

  // Back from the debug text, the GUI continues on what it already drew.
  if (kind == XrLayerKind::GUI && previous == XrLayerKind::DEBUG_PANEL)
    return;

  // Over a video that is not full screen the GUI has already drawn the rest of the window, so
  // only the video's area is made transparent.
  if (kind == XrLayerKind::GUI && !GetGfxContext().IsFullScreenVideo())
  {
    SetAlphaBlendEnable(false);
    CGUITextureD3D::DrawQuad(videoRect, 0x00000000);
    SetAlphaBlendEnable(true);
    return;
  }

  // Only the video is opaque; what is drawn over it must leave it visible.
  float clearColor[4] = {0.0f, 0.0f, 0.0f, kind == XrLayerKind::VIDEO ? 1.0f : 0.0f};
  m_deviceResources->ClearRenderTarget(m_deviceResources->GetBackBuffer().GetRenderTarget(),
                                       clearColor);
}

void CWinSystemOpenXR::PresentRenderImpl(bool rendered)
{
  if (!m_xrAvailable)
  {
    CWinSystemWin32DX::PresentRenderImpl(rendered);
    return;
  }

  std::unique_lock lock(m_xrMutex);
  m_frameInProgress = false;
  m_lastPresent = std::chrono::steady_clock::now();

  const bool wasAttached = m_xrAttached;
  if (wasAttached)
  {
    RenderDebugPreview();
    m_deviceResources->FinishCommandList();
    m_deviceResources->DetachExternalBackBuffer();
    m_xrAttached = false;
  }

  for (size_t i = 0; i < m_targets.size(); ++i)
  {
    const auto kind = static_cast<XrLayerKind>(i);
    for (int eye = 0; eye < 2; ++eye)
    {
      if (m_targets[i][eye].texture)
        m_xr.ReleaseImage(kind, eye);
    }
    if (rendered && wasAttached)
      m_xr.SetLayerVisible(kind, m_used[i][0], m_used[i][1]);
  }
  m_targets = {};

  m_xr.ProcessEvents();
  if (m_xr.CanRecover())
    TryRecover();
  SetGamepadActive(m_xr.IsRunning());
  UpdatePlacement();
  UpdateAutoPause();

  // The GUI is rendered once per eye while the headset shows it; the desktop window needs one pass.
  CGraphicContext& gfx = GetGfxContext();
  if (m_xr.IsRunning())
    gfx.SetStereoMode(RenderStereoMode::SEPARATE_EYES);
  else if (gfx.GetStereoMode() == RenderStereoMode::SEPARATE_EYES)
    gfx.SetStereoMode(RenderStereoMode::OFF);

  // The runtime's dashboard takes the desktop foreground, and keyboard input follows it.
  const bool focused = m_xr.IsFocused();
  if (focused && !m_wasFocused && GetForegroundWindow() != m_hWnd)
    SetForegroundWindowInternal(m_hWnd);
  m_wasFocused = focused;

  if (m_xr.IsRunning())
  {
    if (rendered && !wasAttached)
      m_deviceResources->FinishCommandList(false);
    m_xr.SubmitFrame();
  }
  else
  {
    CWinSystemWin32DX::PresentRenderImpl(rendered);
  }
}

void CWinSystemOpenXR::UpdatePlacement()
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
  placement.debugScale = fraction(CSettings::SETTING_VIDEOSCREEN_XRDEBUGWIDTH);
  placement.debugGap = lengthMeters(CSettings::SETTING_VIDEOSCREEN_XRDEBUGGAP);
  placement.debugVertical = fraction(CSettings::SETTING_VIDEOSCREEN_XRDEBUGVERTICAL);
  placement.depthComfort = fraction(CSettings::SETTING_VIDEOSCREEN_XRDEPTHSTRENGTH);
  m_xr.SetPlacement(placement);
}

void CWinSystemOpenXR::RenderDebugPreview()
{
  const auto settingsComponent = CServiceBroker::GetSettingsComponent();
  const bool enabled =
      settingsComponent && settingsComponent->GetSettings()->GetBool(
                               CSettings::SETTING_VIDEOSCREEN_XRDEBUGPREVIEW);
  if (!enabled)
  {
    if (m_debugPreviewActive)
      m_debugPreview.Dispose();
    m_debugPreviewActive = false;
    return;
  }

  // The player's own debug information is already on this layer.
  if (m_used[static_cast<size_t>(XrLayerKind::DEBUG_PANEL)][0])
    return;

  if (!m_debugPreviewActive)
  {
    m_debugPreview.Initialize();

    DEBUG_INFO_PLAYER info;
    info.audio = "Player: aud:ac3 passthrough, 48000 Hz, 5.1 channels, delay: 0.000 s";
    info.video = "Player: vid:hevc hw, 3840x2160 (8-bit) 23.976 fps, deint: none";
    info.player = "Player: a/v:+0.002 s, dropped:0 skipped:0 pc:2 cpu:3% a/v err:0";
    info.vsync = "VSyncOff: 0.1 latency: 22.200  VSync: refresh:90.000 missed:0 speed:100.000%";
    info.display = "Headset: 90.0 Hz, latency 12.3 ms, IPD 63.0 mm, FOCUSED";
    m_debugPreview.SetInfo(info);
    m_debugPreviewActive = true;
  }

  CGraphicContext& gfx = GetGfxContext();
  CRect rect(0.0f, 0.0f, static_cast<float>(gfx.GetWidth()), static_cast<float>(gfx.GetHeight()));
  m_eye = 0;
  SetRenderLayer(RenderLayer::DEBUG_OVERLAY, rect);
  m_debugPreview.Render(rect, rect, rect);
}

void CWinSystemOpenXR::UpdateAutoPause()
{
  const auto appPlayer = CServiceBroker::GetAppComponents().GetComponent<CApplicationPlayer>();
  if (!appPlayer)
    return;

  const bool paused = appPlayer->IsPausedPlayback();
  const bool playing = appPlayer->IsPlayingVideo() && !paused;
  switch (m_autoPause.Update(m_xr.IsVisible(), playing, paused))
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

void CWinSystemOpenXR::TryRecover()
{
  const auto now = CXrRecoveryPolicy::Clock::now();
  if (!m_recovery.ShouldAttempt(now))
    return;

  CLog::Log(LOGINFO, "OpenXR: trying to restore the session");
  const bool recovered = m_xr.Recover(m_deviceResources->GetD3DDevice(), m_adapterLuid);
  m_recovery.OnAttempt(now, recovered);
  if (recovered)
    m_recovery.Reset();
  else if (m_recovery.GaveUp())
    CLog::Log(LOGERROR, "OpenXR: unable to restore the session, using the desktop window");
}

std::unique_ptr<CVideoSync> CWinSystemOpenXR::GetVideoSync(CVideoReferenceClock* clock)
{
  if (!m_xrAvailable)
    return CWinSystemWin32DX::GetVideoSync(clock);

  return std::make_unique<CVideoSyncOpenXR>(clock, m_frameTimer);
}

float CWinSystemOpenXR::GetDisplayLatency()
{
  return m_xrAvailable ? m_frameTimer->GetLatencyMs() : CWinSystemWin32DX::GetDisplayLatency();
}

float CWinSystemOpenXR::GetDisplayRefreshRate()
{
  return m_xrAvailable ? m_frameTimer->GetFps() : 0.0f;
}

XrDebugStats CWinSystemOpenXR::GetDebugStats()
{
  std::unique_lock lock(m_xrMutex);
  XrDebugStats stats = m_xr.GetDebugStats();
  stats.refreshRate = m_frameTimer->GetFps();
  stats.latencyMs = m_frameTimer->GetLatencyMs();
  return stats;
}

DEBUG_INFO_RENDER CWinSystemOpenXR::GetDebugInfo()
{
  if (!m_xrAvailable)
    return CWinSystemWin32DX::GetDebugInfo();

  const XrDebugStats stats = GetDebugStats();
  DEBUG_INFO_RENDER info;
  info.renderFlags = FormatLayerDebugLine(stats);
  info.videoOutput = FormatHeadsetDebugLine(stats);
  return info;
}

std::string CWinSystemOpenXR::GetDisplayDebugInfo()
{
  return m_xrAvailable ? FormatHeadsetDebugLine(GetDebugStats()) : std::string();
}

} // namespace KODI::WINDOWING::OPENXR

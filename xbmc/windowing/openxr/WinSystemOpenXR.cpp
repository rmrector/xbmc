/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "WinSystemOpenXR.h"

#include "ServiceBroker.h"
#include "cores/VideoPlayer/VideoRenderers/DebugInfo.h"
#include "guilib/GUITextureD3D.h"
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
  bool available = m_xr.Initialize(m_adapterLuid);
  if (available)
  {
    m_deviceResources = DX::DeviceResources::Get();
    available = m_deviceResources->LockAdapter(m_adapterLuid);
    if (!available)
      CLog::Log(LOGERROR, "OpenXR: the adapter required by the runtime was not found");
  }
  if (!available)
    CLog::Log(LOGWARNING, "OpenXR: unavailable, using the desktop window");
  m_core.SetAvailable(available);

  if (!CWinSystemWin32DX::CreateNewWindow(name, fullScreen, res))
    return false;

  if (m_core.IsAvailable() && !m_xr.CreateSession(m_deviceResources->GetD3DDevice()))
    m_core.SetAvailable(false);

  m_core.Attach(m_xr);

  if (m_core.IsAvailable())
  {
    m_core.WaitForSessionRunning(m_xr);
    m_core.StartKeepAlive(m_xr);
  }

  return true;
}

bool CWinSystemOpenXR::DestroyRenderSystem()
{
  // The keep-alive thread keeps showing this until the session is destroyed with the window
  // system, so the headset isn't left in empty space while the rest of Kodi shuts down.
  if (m_core.IsAvailable() && m_xr.IsRunning())
  {
    ShowSplash(CServiceBroker::GetResourcesComponent().GetLocalizeStrings().Get(13005));
  }

  m_core.SetGamepadActive(false);
  m_core.SetAvailable(false);
  return CWinSystemWin32DX::DestroyRenderSystem();
}

bool CWinSystemOpenXR::DestroyWindowSystem()
{
  m_core.StopKeepAlive();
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
  if (!m_core.IsAvailable())
    return true;

  m_core.OnFrameBegin();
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
  if (!m_core.IsAvailable())
  {
    CWinSystemWin32DX::PresentRenderImpl(rendered);
    return;
  }

  const auto lock = m_core.OnPresent();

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
  m_core.SetGamepadActive(m_xr.IsRunning());
  m_core.UpdatePlacement(m_xr);
  m_core.UpdateAutoPause(m_xr);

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

void CWinSystemOpenXR::TryRecover()
{
  m_core.TryRecover([this] { return m_xr.Recover(m_deviceResources->GetD3DDevice(), m_adapterLuid); });
}

std::unique_ptr<CVideoSync> CWinSystemOpenXR::GetVideoSync(CVideoReferenceClock* clock)
{
  if (!m_core.IsAvailable())
    return CWinSystemWin32DX::GetVideoSync(clock);

  return m_core.CreateVideoSync(clock);
}

float CWinSystemOpenXR::GetDisplayLatency()
{
  return m_core.IsAvailable() ? m_core.GetLatencyMs() : CWinSystemWin32DX::GetDisplayLatency();
}

float CWinSystemOpenXR::GetDisplayRefreshRate()
{
  return m_core.IsAvailable() ? m_core.GetRefreshRate() : 0.0f;
}

DEBUG_INFO_RENDER CWinSystemOpenXR::GetDebugInfo()
{
  return m_core.IsAvailable() ? m_core.GetDebugInfo(m_xr) : CWinSystemWin32DX::GetDebugInfo();
}

std::string CWinSystemOpenXR::GetDisplayDebugInfo()
{
  return m_core.IsAvailable() ? m_core.GetDisplayDebugInfo(m_xr) : std::string();
}

} // namespace KODI::WINDOWING::OPENXR

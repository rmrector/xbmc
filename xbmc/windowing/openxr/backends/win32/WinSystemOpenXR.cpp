/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/backends/win32/WinSystemOpenXR.h"

#include "application/Application.h"
#include "cores/VideoPlayer/VideoRenderers/DebugInfo.h"
#include "ServiceBroker.h"
#include "guilib/GUITextureD3D.h"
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

  // The headset's GUI is its own size, so the display's mode is never changed for it.
  m_guiSize = {};
  if (available)
  {
    m_guiSize = ComputeGuiSize(CServiceBroker::GetSettingsComponent()->GetSettings()->GetInt(
        CSettings::SETTING_VIDEOSCREEN_XRGUIASPECT));
    if (m_guiSize.width > 0)
    {
      CLog::Log(LOGINFO, "OpenXR: interface {}x{}", m_guiSize.width, m_guiSize.height);
      m_deviceResources->SetOutputSizeOverride(static_cast<float>(m_guiSize.width),
                                               static_cast<float>(m_guiSize.height));
    }
  }

  if (!CWinSystemWin32DX::CreateNewWindow(name, fullScreen, res))
    return false;

  if (m_core.IsAvailable() && !m_xr.CreateSession(m_deviceResources->GetD3DDevice()))
    m_core.SetAvailable(false);

  if (!m_core.IsAvailable() && m_guiSize.width > 0)
  {
    m_guiSize = {};
    m_deviceResources->SetOutputSizeOverride(0.0f, 0.0f);
  }

  m_core.Attach(m_xr);

  if (m_core.IsAvailable())
  {
    m_deviceResources->SetCommandListObserver(&m_gpuTimer);
    m_core.WaitForSessionRunning(m_xr);
    m_core.StartKeepAlive(m_xr);
  }

  return true;
}

bool CWinSystemOpenXR::DestroyRenderSystem()
{
  m_core.SetGamepadActive(false);
  m_core.SetAvailable(false);
  if (m_deviceResources)
    m_deviceResources->SetCommandListObserver(nullptr);
  m_gpuTimer.Release();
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
  if (m_xrAttached)
    m_gpuTimer.BeginFrame();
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

bool CWinSystemOpenXR::GetGuiSize(int& width, int& height)
{
  if (m_guiSize.width <= 0)
    return false;

  width = m_guiSize.width;
  height = m_guiSize.height;
  return true;
}

int CWinSystemOpenXR::GetBufferAge()
{
  return m_xrAttached ? 0 : CWinSystemWin32DX::GetBufferAge();
}

void CWinSystemOpenXR::SetRenderLayer(RenderLayer layer, const CRect& videoRect)
{
  if (!m_xrAttached)
    return;

  if (layer == RenderLayer::GUI)
  {
    const CRect picture = GetGfxContext().IsFullScreenVideo() ? videoRect : CRect();
    m_xr.SetVideoRect(picture.x1, picture.y1, picture.Width(), picture.Height());
  }

  XrLayerKind kind{XrLayerKind::GUI};
  switch (layer)
  {
    case RenderLayer::VIDEO:
      kind = XrLayerKind::VIDEO;
      break;
    case RenderLayer::SUBTITLES:
      kind = XrLayerKind::SUBTITLES;
      break;
    case RenderLayer::GUI:
      break;
  }

  if (!AttachLayer(kind))
    return;
  m_currentLayer = kind;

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

  const bool wasAttached = m_xrAttached;
  const auto lock = m_core.OnPresent(rendered && wasAttached);

  if (wasAttached)
  {
    m_core.RenderOverlays(m_xr, [this](XrLayerKind kind, int& width, int& height)
                          { return BeginOverlay(kind, width, height); });
    m_deviceResources->FinishCommandList();
    m_deviceResources->DetachExternalBackBuffer();
    m_gpuTimer.EndFrame();
    m_xrAttached = false;
  }

  std::vector<float> gpuFrames;
  m_gpuTimer.TakeFinished(gpuFrames);
  m_core.AddGpuTimes(gpuFrames);

  for (size_t i = 0; i < m_targets.size(); ++i)
  {
    const auto kind = static_cast<XrLayerKind>(i);
    for (int eye = 0; eye < 2; ++eye)
    {
      if (m_targets[i][eye].texture)
        m_xr.ReleaseImage(kind, eye);
    }
    // An overlay is redrawn only when due; in between its last image stays.
    if (rendered && wasAttached)
    {
      if (m_core.HasOverlay(kind))
        m_xr.SetLayerVisible(kind, m_core.IsOverlayActive(kind), false);
      else
        m_xr.SetLayerVisible(kind, m_used[i][0], m_used[i][1]);
    }
  }
  m_targets = {};

  m_xr.ProcessEvents();
  if (m_xr.CanRecover())
    TryRecover();
  m_core.SetGamepadActive(m_xr.IsRunning());
  m_core.UpdatePlacement(m_xr);
  m_core.UpdateAutoPause(m_xr);
  m_core.UpdateRefreshRate(m_xr);
  m_core.UpdateDashboard(m_xr);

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

  // Windows may refuse the foreground request; the gamepad drops presses while the app is unfocused.
  if (focused && !g_application.m_AppFocused)
  {
    g_application.m_AppFocused = true;
    NotifyAppFocusChange(true);
  }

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

bool CWinSystemOpenXR::KeepsLastFrame()
{
  return m_core.KeepsLastFrame(m_xr);
}

bool CWinSystemOpenXR::PresentUnchangedFrame()
{
  if (!m_core.CanPresentUnchanged(m_xr))
    return false;

  PresentRenderImpl(false);
  return true;
}

bool CWinSystemOpenXR::BeginOverlay(XrLayerKind kind, int& width, int& height)
{
  m_eye = 0;
  if (!AttachLayer(kind))
    return false;

  float clearColor[4] = {0.0f, 0.0f, 0.0f, 0.0f};
  m_deviceResources->ClearRenderTarget(m_deviceResources->GetBackBuffer().GetRenderTarget(),
                                       clearColor);

  CGraphicContext& gfx = GetGfxContext();
  width = gfx.GetWidth();
  height = gfx.GetHeight();
  return true;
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

} // namespace KODI::WINDOWING::OPENXR

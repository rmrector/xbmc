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
#include "guilib/GUITextureD3D.h"
#include "peripherals/Peripherals.h"
#include "resources/LocalizeStrings.h"
#include "resources/ResourcesComponent.h"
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
  LUID adapterLuid{};
  m_xrAvailable = m_xr.Initialize(adapterLuid);
  if (m_xrAvailable)
  {
    m_deviceResources = DX::DeviceResources::Get();
    m_xrAvailable = m_deviceResources->LockAdapter(adapterLuid);
    if (!m_xrAvailable)
      CLog::Log(LOGERROR, "OpenXR: the adapter required by the runtime was not found");
  }
  if (!m_xrAvailable)
    CLog::Log(LOGWARNING, "OpenXR: unavailable, using the desktop window");

  if (!CWinSystemWin32DX::CreateNewWindow(name, fullScreen, res))
    return false;

  if (m_xrAvailable && !m_xr.CreateSession(m_deviceResources->GetD3DDevice()))
    m_xrAvailable = false;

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
    case RenderLayer::GUI:
      break;
  }

  if (!AttachLayer(kind))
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
  SetGamepadActive(m_xr.IsRunning());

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

} // namespace KODI::WINDOWING::OPENXR

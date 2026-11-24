/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "WinSystemOpenXR.h"

#include "utils/log.h"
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

  return true;
}

bool CWinSystemOpenXR::DestroyRenderSystem()
{
  m_xr.Shutdown();
  m_xrAvailable = false;
  return CWinSystemWin32DX::DestroyRenderSystem();
}

bool CWinSystemOpenXR::BeginRender()
{
  if (!CWinSystemWin32DX::BeginRender())
    return false;

  m_xrAttached = false;
  if (!m_xrAvailable || !m_xr.IsRunning())
    return true;

  const auto size = m_deviceResources->GetOutputSize();
  ID3D11Texture2D* texture{nullptr};
  DXGI_FORMAT viewFormat{DXGI_FORMAT_UNKNOWN};
  if (!m_xr.AcquireImage(static_cast<int>(std::lround(size.Width)),
                         static_cast<int>(std::lround(size.Height)), texture, viewFormat))
    return true;

  if (m_deviceResources->AttachExternalBackBuffer(texture, viewFormat))
    m_xrAttached = true;
  else
    m_xr.ReleaseImage();

  return true;
}

void CWinSystemOpenXR::PresentRenderImpl(bool rendered)
{
  if (!m_xrAvailable)
  {
    CWinSystemWin32DX::PresentRenderImpl(rendered);
    return;
  }

  const bool wasAttached = m_xrAttached;
  if (wasAttached)
  {
    m_deviceResources->FinishCommandList();
    m_deviceResources->DetachExternalBackBuffer();
    m_xr.ReleaseImage();
    m_xrAttached = false;
  }

  m_xr.ProcessEvents();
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

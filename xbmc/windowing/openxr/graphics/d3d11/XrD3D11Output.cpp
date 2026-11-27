/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/graphics/d3d11/XrD3D11Output.h"

#include "utils/log.h"

namespace KODI::WINDOWING::OPENXR
{

bool CXrD3D11Output::Initialize(LUID& adapterLuid)
{
  if (!CXrOutput::Initialize())
    return false;

  adapterLuid = m_requirements.adapterLuid;
  return true;
}

XrResult CXrD3D11Output::QueryGraphicsRequirements()
{
  return m_binding.GetRequirements(m_loader, m_instance, GetSystemId(), m_requirements);
}

std::vector<std::string> CXrD3D11Output::OptionalExtensions() const
{
  return {XR_KHR_WIN32_CONVERT_PERFORMANCE_COUNTER_TIME_EXTENSION_NAME};
}

void CXrD3D11Output::OnInstanceCreated()
{
  m_convertTime = nullptr;
  if (IsExtensionEnabled(XR_KHR_WIN32_CONVERT_PERFORMANCE_COUNTER_TIME_EXTENSION_NAME))
    m_convertTime = reinterpret_cast<PFN_xrConvertTimeToWin32PerformanceCounterKHR>(
        m_loader.GetProcAddress(m_instance, "xrConvertTimeToWin32PerformanceCounterKHR"));
}

bool CXrD3D11Output::ConvertToHostCounter(XrTime time, int64_t& counter) const
{
  LARGE_INTEGER display{};
  if (!m_convertTime || XR_FAILED(m_convertTime(m_instance, time, &display)))
    return false;

  counter = display.QuadPart;
  return true;
}

bool CXrD3D11Output::CreateSession(ID3D11Device* device)
{
  if (!device)
    return false;

  m_binding.SetDevice(device);
  return CXrOutput::CreateSession();
}

bool CXrD3D11Output::Recover(ID3D11Device* device, const LUID& adapterLuid)
{
  if (IsSessionCreated())
    return true;

  if (IsInstanceLossPending())
  {
    Shutdown();
    LUID luid{};
    if (!Initialize(luid))
      return false;

    if (luid.LowPart != adapterLuid.LowPart || luid.HighPart != adapterLuid.HighPart)
    {
      CLog::Log(LOGERROR, "OpenXR: the runtime now requires another adapter");
      Shutdown();
      return false;
    }
  }

  return CreateSession(device);
}

bool CXrD3D11Output::AcquireImage(XrLayerKind kind,
                                  int eye,
                                  int width,
                                  int height,
                                  ID3D11Texture2D*& texture,
                                  DXGI_FORMAT& viewFormat)
{
  XrImageHandle image = 0;
  int64_t format = 0;
  if (!CXrOutput::AcquireImage(kind, eye, width, height, image, format))
    return false;

  texture = reinterpret_cast<ID3D11Texture2D*>(image);
  viewFormat = GetD3D11RenderViewFormat(static_cast<DXGI_FORMAT>(format));
  return true;
}

} // namespace KODI::WINDOWING::OPENXR

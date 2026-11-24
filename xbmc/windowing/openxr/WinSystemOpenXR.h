/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "XrD3D11Output.h"
#include "windowing/windows/WinSystemWin32DX.h"

#include <memory>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Windows D3D11 windowing that shows the GUI in an OpenXR headset.
 *
 * Selected with --vr. The desktop window stays for input and is used as is when no
 * headset session is running.
 */
class CWinSystemOpenXR : public CWinSystemWin32DX
{
public:
  static void Register();
  static std::unique_ptr<CWinSystemBase> CreateWinSystem();

  bool CreateNewWindow(const std::string& name, bool fullScreen, RESOLUTION_INFO& res) override;
  bool DestroyRenderSystem() override;

  bool BeginRender() override;
  void PresentRenderImpl(bool rendered) override;

private:
  CXrD3D11Output m_xr;
  bool m_xrAvailable{false};
  bool m_xrAttached{false};
};

} // namespace KODI::WINDOWING::OPENXR

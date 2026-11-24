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

#include <array>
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
  void SetRenderLayer(RenderLayer layer, const CRect& videoRect) override;

private:
  struct Target
  {
    ID3D11Texture2D* texture{nullptr};
    DXGI_FORMAT viewFormat{DXGI_FORMAT_UNKNOWN};
  };

  //! Acquires the layer's image if needed and renders into it from now on.
  bool AttachLayer(XrLayerKind kind);

  //! Adds the virtual gamepad while a session runs and removes it afterwards.
  void SetGamepadActive(bool active);

  CXrD3D11Output m_xr;
  bool m_xrAvailable{false};
  bool m_gamepadActive{false};
  //! True when this frame renders into the images of the headset session.
  bool m_xrAttached{false};
  //! Images acquired for the current frame, by layer.
  std::array<Target, XR_LAYER_COUNT> m_targets;
  //! Layers drawn into during the current frame.
  std::array<bool, XR_LAYER_COUNT> m_used{};
};

} // namespace KODI::WINDOWING::OPENXR

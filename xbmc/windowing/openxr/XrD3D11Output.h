/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "XrApiLoader.h"
#include "XrGraphicsBindingD3D11.h"
#include "XrQuadLayout.h"
#include "XrSession.h"
#include "XrSwapchain.h"

#include <memory>
#include <vector>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Presents Kodi's GUI as a quad layer in an OpenXR session using D3D11.
 *
 * Usage: Initialize() before the D3D11 device exists, CreateSession() once it does, then per
 * frame AcquireImage() / render / ReleaseImage() and SubmitFrame(). Everything that was
 * created from the device must be released with DestroySession() before the device goes away.
 */
class CXrD3D11Output
{
public:
  CXrD3D11Output() = default;
  ~CXrD3D11Output() { Shutdown(); }
  CXrD3D11Output(const CXrD3D11Output&) = delete;
  CXrD3D11Output& operator=(const CXrD3D11Output&) = delete;

  //! Creates the instance and returns the adapter the runtime requires. False if no runtime.
  bool Initialize(LUID& adapterLuid);
  bool CreateSession(ID3D11Device* device);
  void DestroySession();
  void Shutdown();

  //! Drains runtime events, which begin and end the session.
  void ProcessEvents();
  //! True while the runtime wants frames.
  bool IsRunning() const { return m_session && m_session->GetState().IsRunning(); }

  /*!
   * \brief Acquires the swapchain image to render the GUI into.
   *
   * The swapchain is recreated when the size changes.
   */
  bool AcquireImage(int width, int height, ID3D11Texture2D*& texture, DXGI_FORMAT& viewFormat);
  void ReleaseImage();

  //! Paces on the runtime and submits the GUI, reusing the last released image.
  void SubmitFrame();

private:
  bool CreateSwapchain(int width, int height);
  void ReleaseSessionChildren();

  CXrApiLoader m_loader;
  CXrGraphicsBindingD3D11 m_binding;
  XrInstance m_instance{XR_NULL_HANDLE};
  XrSystemId m_systemId{XR_NULL_SYSTEM_ID};

  std::unique_ptr<CXrSession> m_session;
  std::unique_ptr<CXrSwapchain> m_swapchain;
  XrSpace m_space{XR_NULL_HANDLE};
  std::vector<ID3D11Texture2D*> m_images;
  DXGI_FORMAT m_viewFormat{DXGI_FORMAT_UNKNOWN};
  int m_width{0};
  int m_height{0};
  bool m_hasImage{false};
  bool m_loggedFirstFrame{false};

  XrCompositionLayerQuad m_quadLayer{XR_TYPE_COMPOSITION_LAYER_QUAD};
};

} // namespace KODI::WINDOWING::OPENXR

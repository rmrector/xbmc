/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/core/IXrApi.h"
#include "windowing/openxr/graphics/XrGraphicsBinding.h"

#include <d3d11.h>
#include <dxgiformat.h>

#define XR_USE_GRAPHICS_API_D3D11
#define XR_USE_PLATFORM_WIN32
#include <openxr/openxr_platform.h>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Format the GUI is rendered with into an image of the given swapchain format.
 *
 * Kodi renders gamma-encoded values. An sRGB swapchain format makes the compositor
 * decode them on sampling, so they are written through the matching UNORM view.
 */
DXGI_FORMAT GetD3D11RenderViewFormat(DXGI_FORMAT swapchainFormat);

class CXrGraphicsBindingD3D11 : public IXrGraphicsBinding
{
public:
  const char* RequiredExtension() const override { return XR_KHR_D3D11_ENABLE_EXTENSION_NAME; }
  const XrBaseInStructure* SessionBinding() const override
  {
    return reinterpret_cast<const XrBaseInStructure*>(&m_binding);
  }
  int64_t ChooseSwapchainFormat(const std::vector<int64_t>& supported) const override;

  //! Queries the adapter and minimum feature level the runtime requires.
  XrResult GetRequirements(const IXrApi& api,
                           XrInstance instance,
                           XrSystemId systemId,
                           XrGraphicsRequirementsD3D11KHR& requirements) const;

  //! The device must have been created on the adapter from GetRequirements().
  void SetDevice(ID3D11Device* device);

  //! The handles are ID3D11Texture2D pointers.
  XrResult EnumerateImages(IXrApi& api,
                           XrSwapchain swapchain,
                           std::vector<XrImageHandle>& images) const override;

private:
  XrGraphicsBindingD3D11KHR m_binding = XrStruct<XrGraphicsBindingD3D11KHR>(XR_TYPE_GRAPHICS_BINDING_D3D11_KHR);
};

} // namespace KODI::WINDOWING::OPENXR

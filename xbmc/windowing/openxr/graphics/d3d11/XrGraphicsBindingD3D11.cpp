/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/graphics/d3d11/XrGraphicsBindingD3D11.h"

#include <algorithm>
#include <array>

namespace KODI::WINDOWING::OPENXR
{

DXGI_FORMAT GetD3D11RenderViewFormat(DXGI_FORMAT swapchainFormat)
{
  switch (swapchainFormat)
  {
    case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
      return DXGI_FORMAT_B8G8R8A8_UNORM;
    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
      return DXGI_FORMAT_R8G8B8A8_UNORM;
    default:
      return swapchainFormat;
  }
}

int64_t CXrGraphicsBindingD3D11::ChooseSwapchainFormat(const std::vector<int64_t>& supported) const
{
  constexpr std::array<DXGI_FORMAT, 4> preferred{
      DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,
      DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_FORMAT_R8G8B8A8_UNORM};

  for (const DXGI_FORMAT format : preferred)
  {
    if (std::find(supported.begin(), supported.end(), static_cast<int64_t>(format)) !=
        supported.end())
      return format;
  }
  return 0;
}

XrResult CXrGraphicsBindingD3D11::GetRequirements(
    const IXrApi& api,
    XrInstance instance,
    XrSystemId systemId,
    XrGraphicsRequirementsD3D11KHR& requirements) const
{
  const auto fn = reinterpret_cast<PFN_xrGetD3D11GraphicsRequirementsKHR>(
      api.GetProcAddress(instance, "xrGetD3D11GraphicsRequirementsKHR"));
  if (!fn)
    return XR_ERROR_FUNCTION_UNSUPPORTED;

  requirements = XrStruct<XrGraphicsRequirementsD3D11KHR>(XR_TYPE_GRAPHICS_REQUIREMENTS_D3D11_KHR);
  return fn(instance, systemId, &requirements);
}

void CXrGraphicsBindingD3D11::SetDevice(ID3D11Device* device)
{
  m_binding.device = device;
}

XrResult CXrGraphicsBindingD3D11::EnumerateImages(IXrApi& api,
                                                  XrSwapchain swapchain,
                                                  std::vector<XrImageHandle>& textures) const
{
  textures.clear();

  uint32_t count = 0;
  XrResult result = api.EnumerateSwapchainImages(swapchain, 0, &count, nullptr);
  if (XR_FAILED(result))
    return result;

  std::vector<XrSwapchainImageD3D11KHR> images(count, XrStruct<XrSwapchainImageD3D11KHR>(XR_TYPE_SWAPCHAIN_IMAGE_D3D11_KHR));
  result = api.EnumerateSwapchainImages(
      swapchain, count, &count, reinterpret_cast<XrSwapchainImageBaseHeader*>(images.data()));
  if (XR_FAILED(result))
    return result;

  for (uint32_t i = 0; i < count; ++i)
    textures.push_back(reinterpret_cast<XrImageHandle>(images[i].texture));
  return XR_SUCCESS;
}

} // namespace KODI::WINDOWING::OPENXR

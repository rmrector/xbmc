/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/graphics/d3d11/XrGraphicsBindingD3D11.h"

#include "windowing/openxr/test/FakeXrApi.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
int64_t F(DXGI_FORMAT format)
{
  return static_cast<int64_t>(format);
}
} // namespace

TEST(TestXrGraphicsBindingD3D11, PrefersBgraSrgb)
{
  CXrGraphicsBindingD3D11 binding;
  const std::vector<int64_t> formats{F(DXGI_FORMAT_R8G8B8A8_UNORM),
                                     F(DXGI_FORMAT_R8G8B8A8_UNORM_SRGB),
                                     F(DXGI_FORMAT_B8G8R8A8_UNORM_SRGB)};
  EXPECT_EQ(binding.ChooseSwapchainFormat(formats), F(DXGI_FORMAT_B8G8R8A8_UNORM_SRGB));
}

TEST(TestXrGraphicsBindingD3D11, FallsBackToUnorm)
{
  CXrGraphicsBindingD3D11 binding;
  const std::vector<int64_t> formats{F(DXGI_FORMAT_R16G16B16A16_FLOAT),
                                     F(DXGI_FORMAT_R8G8B8A8_UNORM)};
  EXPECT_EQ(binding.ChooseSwapchainFormat(formats), F(DXGI_FORMAT_R8G8B8A8_UNORM));
}

TEST(TestXrGraphicsBindingD3D11, NoUsableFormatReturnsZero)
{
  CXrGraphicsBindingD3D11 binding;
  EXPECT_EQ(binding.ChooseSwapchainFormat({F(DXGI_FORMAT_R16G16B16A16_FLOAT)}), 0);
  EXPECT_EQ(binding.ChooseSwapchainFormat({}), 0);
}

TEST(TestXrGraphicsBindingD3D11, RenderViewDropsSrgb)
{
  EXPECT_EQ(GetD3D11RenderViewFormat(DXGI_FORMAT_B8G8R8A8_UNORM_SRGB), DXGI_FORMAT_B8G8R8A8_UNORM);
  EXPECT_EQ(GetD3D11RenderViewFormat(DXGI_FORMAT_R8G8B8A8_UNORM_SRGB), DXGI_FORMAT_R8G8B8A8_UNORM);
  EXPECT_EQ(GetD3D11RenderViewFormat(DXGI_FORMAT_R8G8B8A8_UNORM), DXGI_FORMAT_R8G8B8A8_UNORM);
}

TEST(TestXrGraphicsBindingD3D11, RequirementsFailWithoutExtensionFunction)
{
  CXrGraphicsBindingD3D11 binding;
  TEST::CFakeXrApi api;
  XrGraphicsRequirementsD3D11KHR requirements{};
  EXPECT_EQ(binding.GetRequirements(api, XR_NULL_HANDLE, 1, requirements),
            XR_ERROR_FUNCTION_UNSUPPORTED);
}

TEST(TestXrGraphicsBindingD3D11, SessionBindingCarriesDevice)
{
  CXrGraphicsBindingD3D11 binding;
  auto* device = reinterpret_cast<ID3D11Device*>(0x1234);
  binding.SetDevice(device);

  const auto* header = binding.SessionBinding();
  ASSERT_EQ(header->type, XR_TYPE_GRAPHICS_BINDING_D3D11_KHR);
  EXPECT_EQ(reinterpret_cast<const XrGraphicsBindingD3D11KHR*>(header)->device, device);
}

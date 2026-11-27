/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/graphics/gl/XrGraphicsBindingGL.h"

#include <algorithm>
#include <array>

namespace KODI::WINDOWING::OPENXR
{

namespace
{
template<typename Image>
XrResult EnumerateGLImages(IXrApi& api,
                           XrSwapchain swapchain,
                           XrStructureType type,
                           std::vector<XrImageHandle>& textures)
{
  uint32_t count = 0;
  XrResult result = api.EnumerateSwapchainImages(swapchain, 0, &count, nullptr);
  if (XR_FAILED(result))
    return result;

  std::vector<Image> images(count, XrStruct<Image>(type));
  result = api.EnumerateSwapchainImages(
      swapchain, count, &count, reinterpret_cast<XrSwapchainImageBaseHeader*>(images.data()));
  if (XR_FAILED(result))
    return result;

  for (uint32_t i = 0; i < count; ++i)
    textures.push_back(static_cast<XrImageHandle>(images[i].image));
  return XR_SUCCESS;
}
} // namespace

const char* CXrGraphicsBindingGL::RequiredExtension() const
{
  return m_api == Api::GLES ? XR_KHR_OPENGL_ES_ENABLE_EXTENSION_NAME
                            : XR_KHR_OPENGL_ENABLE_EXTENSION_NAME;
}

int64_t CXrGraphicsBindingGL::ChooseSwapchainFormat(const std::vector<int64_t>& supported) const
{
  constexpr std::array<int64_t, 2> preferred{XR_GL_SRGB8_ALPHA8, XR_GL_RGBA8};

  for (const int64_t format : preferred)
  {
    if (std::find(supported.begin(), supported.end(), format) != supported.end())
      return format;
  }
  return 0;
}

XrResult CXrGraphicsBindingGL::GetRequirements(const IXrApi& api,
                                               XrInstance instance,
                                               XrSystemId systemId,
                                               XrVersion& minVersion,
                                               XrVersion& maxVersion) const
{
  if (m_api == Api::GLES)
  {
    const auto fn = reinterpret_cast<PFN_xrGetOpenGLESGraphicsRequirementsKHR>(
        api.GetProcAddress(instance, "xrGetOpenGLESGraphicsRequirementsKHR"));
    if (!fn)
      return XR_ERROR_FUNCTION_UNSUPPORTED;

    XrGraphicsRequirementsOpenGLESKHR requirements = XrStruct<XrGraphicsRequirementsOpenGLESKHR>(XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR);
    const XrResult result = fn(instance, systemId, &requirements);
    minVersion = requirements.minApiVersionSupported;
    maxVersion = requirements.maxApiVersionSupported;
    return result;
  }

  const auto fn = reinterpret_cast<PFN_xrGetOpenGLGraphicsRequirementsKHR>(
      api.GetProcAddress(instance, "xrGetOpenGLGraphicsRequirementsKHR"));
  if (!fn)
    return XR_ERROR_FUNCTION_UNSUPPORTED;

  XrGraphicsRequirementsOpenGLKHR requirements = XrStruct<XrGraphicsRequirementsOpenGLKHR>(XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_KHR);
  const XrResult result = fn(instance, systemId, &requirements);
  minVersion = requirements.minApiVersionSupported;
  maxVersion = requirements.maxApiVersionSupported;
  return result;
}

XrResult CXrGraphicsBindingGL::EnumerateImages(IXrApi& api,
                                               XrSwapchain swapchain,
                                               std::vector<XrImageHandle>& textures) const
{
  textures.clear();

  if (m_api == Api::GLES)
    return EnumerateGLImages<XrSwapchainImageOpenGLESKHR>(
        api, swapchain, XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR, textures);
  return EnumerateGLImages<XrSwapchainImageOpenGLKHR>(api, swapchain,
                                                      XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_KHR, textures);
}

} // namespace KODI::WINDOWING::OPENXR

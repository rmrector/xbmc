/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/graphics/gl/XrGraphicsBindingGL.h"

#include "windowing/openxr/test/FakeXrApi.h"

#include <cstring>

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
constexpr int64_t GL_SRGB8 = 0x8C41;
constexpr int64_t GL_RGB8 = 0x8051;
constexpr int64_t GL_RGBA16F = 0x881A;

//! Hands out GL or GLES images with consecutive texture names.
class CImageApi : public TEST::CFakeXrApi
{
public:
  XrStructureType lastType{XR_TYPE_UNKNOWN};

  XrResult EnumerateSwapchainImages(XrSwapchain,
                                    uint32_t capacity,
                                    uint32_t* count,
                                    XrSwapchainImageBaseHeader* images) override
  {
    *count = 3;
    if (capacity == 0)
      return XR_SUCCESS;
    lastType = images[0].type;
    for (uint32_t i = 0; i < capacity; ++i)
    {
      // Both image structures are a header followed by the texture name.
      auto* bytes = reinterpret_cast<uint8_t*>(images) + i * ImageSize();
      const uint32_t name = 10 + i;
      std::memcpy(bytes + sizeof(XrSwapchainImageBaseHeader), &name, sizeof(name));
    }
    return XR_SUCCESS;
  }

private:
  static constexpr size_t ImageSize() { return sizeof(XrSwapchainImageOpenGLKHR); }
};
} // namespace

TEST(TestXrGraphicsBindingGL, PrefersSrgbWithAlpha)
{
  CXrGraphicsBindingGL binding(CXrGraphicsBindingGL::Api::GL);
  EXPECT_EQ(binding.ChooseSwapchainFormat({XR_GL_RGBA8, XR_GL_SRGB8_ALPHA8, GL_SRGB8}),
            XR_GL_SRGB8_ALPHA8);
}

TEST(TestXrGraphicsBindingGL, FallsBackToRgba8)
{
  CXrGraphicsBindingGL binding(CXrGraphicsBindingGL::Api::GLES);
  EXPECT_EQ(binding.ChooseSwapchainFormat({GL_RGBA16F, XR_GL_RGBA8}), XR_GL_RGBA8);
}

TEST(TestXrGraphicsBindingGL, FormatsWithoutAlphaAreNotUsable)
{
  CXrGraphicsBindingGL binding(CXrGraphicsBindingGL::Api::GL);
  EXPECT_EQ(binding.ChooseSwapchainFormat({GL_SRGB8, GL_RGB8}), 0);
  EXPECT_EQ(binding.ChooseSwapchainFormat({}), 0);
}

TEST(TestXrGraphicsBindingGL, ExtensionFollowsApi)
{
  EXPECT_STREQ(CXrGraphicsBindingGL(CXrGraphicsBindingGL::Api::GL).RequiredExtension(),
               "XR_KHR_opengl_enable");
  EXPECT_STREQ(CXrGraphicsBindingGL(CXrGraphicsBindingGL::Api::GLES).RequiredExtension(),
               "XR_KHR_opengl_es_enable");
}

TEST(TestXrGraphicsBindingGL, RequirementsFailWithoutExtensionFunction)
{
  TEST::CFakeXrApi api;
  XrVersion minVersion = 0;
  XrVersion maxVersion = 0;
  EXPECT_EQ(CXrGraphicsBindingGL(CXrGraphicsBindingGL::Api::GL)
                .GetRequirements(api, XR_NULL_HANDLE, 1, minVersion, maxVersion),
            XR_ERROR_FUNCTION_UNSUPPORTED);
  EXPECT_EQ(CXrGraphicsBindingGL(CXrGraphicsBindingGL::Api::GLES)
                .GetRequirements(api, XR_NULL_HANDLE, 1, minVersion, maxVersion),
            XR_ERROR_FUNCTION_UNSUPPORTED);
}

TEST(TestXrGraphicsBindingGL, SessionBindingIsWhatTheWindowSystemSet)
{
  CXrGraphicsBindingGL binding(CXrGraphicsBindingGL::Api::GL);
  EXPECT_EQ(binding.SessionBinding(), nullptr);

  XrBaseInStructure platformBinding{XR_TYPE_UNKNOWN, nullptr};
  binding.SetSessionBinding(&platformBinding);
  EXPECT_EQ(binding.SessionBinding(), &platformBinding);
}

TEST(TestXrGraphicsBindingGL, ImagesAreTextureNames)
{
  CImageApi api;
  std::vector<XrImageHandle> images{99};

  ASSERT_EQ(CXrGraphicsBindingGL(CXrGraphicsBindingGL::Api::GL)
                .EnumerateImages(api, XR_NULL_HANDLE, images),
            XR_SUCCESS);
  EXPECT_EQ(images, (std::vector<XrImageHandle>{10, 11, 12}));
  EXPECT_EQ(api.lastType, XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_KHR);

  ASSERT_EQ(CXrGraphicsBindingGL(CXrGraphicsBindingGL::Api::GLES)
                .EnumerateImages(api, XR_NULL_HANDLE, images),
            XR_SUCCESS);
  EXPECT_EQ(images.size(), 3u);
  EXPECT_EQ(api.lastType, XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR);
}

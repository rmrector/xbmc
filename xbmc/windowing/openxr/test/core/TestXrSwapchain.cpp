/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/core/XrSwapchain.h"
#include "windowing/openxr/test/FakeXrApi.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;
using KODI::WINDOWING::OPENXR::TEST::CFakeXrApi;
using KODI::WINDOWING::OPENXR::TEST::MakeHandle;

namespace
{
const XrSession kSession = MakeHandle<XrSession>(1);
const XrSwapchainCreateInfo kCreateInfo = XrStruct<XrSwapchainCreateInfo>(XR_TYPE_SWAPCHAIN_CREATE_INFO);
} // namespace

TEST(TestXrSwapchain, AcquireWaitsThenReleaseRuns)
{
  CFakeXrApi api;
  CXrSwapchain swapchain(api);
  ASSERT_EQ(swapchain.Create(kSession, kCreateInfo), XR_SUCCESS);

  uint32_t index = 99;
  EXPECT_EQ(swapchain.Acquire(index), XR_SUCCESS);
  EXPECT_TRUE(swapchain.IsAcquired());
  EXPECT_EQ(swapchain.Release(), XR_SUCCESS);
  EXPECT_FALSE(swapchain.IsAcquired());

  const std::vector<std::string> expected{"CreateSwapchain", "AcquireSwapchainImage",
                                          "WaitSwapchainImage", "ReleaseSwapchainImage"};
  EXPECT_EQ(api.calls, expected);
}

TEST(TestXrSwapchain, ReleaseWithoutAcquireDoesNothing)
{
  CFakeXrApi api;
  CXrSwapchain swapchain(api);
  swapchain.Create(kSession, kCreateInfo);

  EXPECT_EQ(swapchain.Release(), XR_SUCCESS);
  EXPECT_EQ(api.Count("ReleaseSwapchainImage"), 0);
}

TEST(TestXrSwapchain, DoubleAcquireIsRejected)
{
  CFakeXrApi api;
  CXrSwapchain swapchain(api);
  swapchain.Create(kSession, kCreateInfo);

  uint32_t index = 0;
  swapchain.Acquire(index);
  EXPECT_EQ(swapchain.Acquire(index), XR_ERROR_CALL_ORDER_INVALID);
  EXPECT_EQ(api.Count("AcquireSwapchainImage"), 1);
}

TEST(TestXrSwapchain, ImageStaysAcquiredWhenWaitFailsAndIsReleasedOnDestroy)
{
  CFakeXrApi api;
  api.waitImageResult = XR_ERROR_RUNTIME_FAILURE;
  {
    CXrSwapchain swapchain(api);
    swapchain.Create(kSession, kCreateInfo);

    uint32_t index = 0;
    EXPECT_EQ(swapchain.Acquire(index), XR_ERROR_RUNTIME_FAILURE);
    EXPECT_TRUE(swapchain.IsAcquired());
  }
  EXPECT_EQ(api.Count("ReleaseSwapchainImage"), 1);
  EXPECT_EQ(api.Count("DestroySwapchain"), 1);
}

TEST(TestXrSwapchain, FailedAcquireIsNotReleased)
{
  CFakeXrApi api;
  api.acquireResult = XR_ERROR_RUNTIME_FAILURE;
  {
    CXrSwapchain swapchain(api);
    swapchain.Create(kSession, kCreateInfo);

    uint32_t index = 0;
    EXPECT_EQ(swapchain.Acquire(index), XR_ERROR_RUNTIME_FAILURE);
    EXPECT_FALSE(swapchain.IsAcquired());
  }
  EXPECT_EQ(api.Count("ReleaseSwapchainImage"), 0);
}

TEST(TestXrSwapchain, DestroyIsIdempotentAndRecreateReplaces)
{
  CFakeXrApi api;
  CXrSwapchain swapchain(api);
  swapchain.Create(kSession, kCreateInfo);
  swapchain.Destroy();
  swapchain.Destroy();
  EXPECT_EQ(api.Count("DestroySwapchain"), 1);

  swapchain.Create(kSession, kCreateInfo);
  swapchain.Create(kSession, kCreateInfo);
  EXPECT_EQ(api.Count("DestroySwapchain"), 2);
}

TEST(TestXrSwapchain, AbandonSkipsRuntimeCalls)
{
  CFakeXrApi api;
  {
    CXrSwapchain swapchain(api);
    swapchain.Create(kSession, kCreateInfo);
    uint32_t index = 0;
    swapchain.Acquire(index);
    swapchain.Abandon();
    EXPECT_FALSE(swapchain.IsAcquired());
  }
  EXPECT_EQ(api.Count("DestroySwapchain"), 0);
  EXPECT_EQ(api.Count("ReleaseSwapchainImage"), 0);
}

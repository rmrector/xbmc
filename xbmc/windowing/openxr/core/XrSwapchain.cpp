/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/core/XrSwapchain.h"

using namespace KODI::WINDOWING::OPENXR;

XrResult CXrSwapchain::Create(XrSession session, const XrSwapchainCreateInfo& createInfo)
{
  Destroy();
  return m_api.CreateSwapchain(session, &createInfo, &m_swapchain);
}

void CXrSwapchain::Destroy()
{
  if (m_swapchain == XR_NULL_HANDLE)
    return;

  Release();
  m_api.DestroySwapchain(m_swapchain);
  m_swapchain = XR_NULL_HANDLE;
}

XrResult CXrSwapchain::Acquire(uint32_t& index)
{
  if (m_acquired)
    return XR_ERROR_CALL_ORDER_INVALID;

  XrSwapchainImageAcquireInfo acquireInfo = XrStruct<XrSwapchainImageAcquireInfo>(XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO);
  XrResult result = m_api.AcquireSwapchainImage(m_swapchain, &acquireInfo, &index);
  if (XR_FAILED(result))
    return result;
  m_acquired = true;

  XrSwapchainImageWaitInfo waitInfo = XrStruct<XrSwapchainImageWaitInfo>(XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO);
  waitInfo.timeout = XR_INFINITE_DURATION;
  return m_api.WaitSwapchainImage(m_swapchain, &waitInfo);
}

XrResult CXrSwapchain::Release()
{
  if (!m_acquired)
    return XR_SUCCESS;

  m_acquired = false;
  XrSwapchainImageReleaseInfo releaseInfo = XrStruct<XrSwapchainImageReleaseInfo>(XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO);
  return m_api.ReleaseSwapchainImage(m_swapchain, &releaseInfo);
}

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <openxr/openxr.h>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Thin dispatch layer over the OpenXR calls used after instance creation.
 *
 * Exists so the session, frame loop and swapchain logic can run against a fake runtime.
 */
class IXrApi
{
public:
  virtual ~IXrApi() = default;

  virtual XrResult CreateSession(XrInstance instance,
                                 const XrSessionCreateInfo* createInfo,
                                 XrSession* session) = 0;
  virtual XrResult DestroySession(XrSession session) = 0;
  virtual XrResult BeginSession(XrSession session, const XrSessionBeginInfo* beginInfo) = 0;
  virtual XrResult EndSession(XrSession session) = 0;
  virtual XrResult RequestExitSession(XrSession session) = 0;
  virtual XrResult PollEvent(XrInstance instance, XrEventDataBuffer* eventData) = 0;

  virtual XrResult WaitFrame(XrSession session,
                             const XrFrameWaitInfo* waitInfo,
                             XrFrameState* frameState) = 0;
  virtual XrResult BeginFrame(XrSession session, const XrFrameBeginInfo* beginInfo) = 0;
  virtual XrResult EndFrame(XrSession session, const XrFrameEndInfo* endInfo) = 0;

  virtual XrResult CreateSwapchain(XrSession session,
                                   const XrSwapchainCreateInfo* createInfo,
                                   XrSwapchain* swapchain) = 0;
  virtual XrResult DestroySwapchain(XrSwapchain swapchain) = 0;
  virtual XrResult AcquireSwapchainImage(XrSwapchain swapchain,
                                         const XrSwapchainImageAcquireInfo* acquireInfo,
                                         uint32_t* index) = 0;
  virtual XrResult WaitSwapchainImage(XrSwapchain swapchain,
                                      const XrSwapchainImageWaitInfo* waitInfo) = 0;
  virtual XrResult ReleaseSwapchainImage(XrSwapchain swapchain,
                                         const XrSwapchainImageReleaseInfo* releaseInfo) = 0;
};

} // namespace KODI::WINDOWING::OPENXR

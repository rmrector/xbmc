/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "IXrApi.h"

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief IXrApi backed by the OpenXR loader, which is loaded at runtime.
 *
 * Nothing is linked against the loader, so a missing loader only makes Load() fail.
 */
class CXrApiLoader : public IXrApi
{
public:
  CXrApiLoader() = default;
  ~CXrApiLoader() override;
  CXrApiLoader(const CXrApiLoader&) = delete;
  CXrApiLoader& operator=(const CXrApiLoader&) = delete;

  //! Loads the loader library. Returns false when it is not installed.
  bool Load();
  void Unload();

  XrResult CreateInstance(const XrInstanceCreateInfo* createInfo, XrInstance* instance);
  XrResult DestroyInstance(XrInstance instance);
  //! Resolves the instance-level functions. Required before any IXrApi call.
  bool BindInstance(XrInstance instance);
  //! Resolves any OpenXR function by name. Pass XR_NULL_HANDLE for pre-instance functions.
  PFN_xrVoidFunction GetProcAddress(XrInstance instance, const char* name) const override;
  XrResult GetInstanceProperties(XrInstance instance, XrInstanceProperties* properties);

  // IXrApi
  XrResult CreateSession(XrInstance instance,
                         const XrSessionCreateInfo* createInfo,
                         XrSession* session) override;
  XrResult DestroySession(XrSession session) override;
  XrResult BeginSession(XrSession session, const XrSessionBeginInfo* beginInfo) override;
  XrResult EndSession(XrSession session) override;
  XrResult RequestExitSession(XrSession session) override;
  XrResult PollEvent(XrInstance instance, XrEventDataBuffer* eventData) override;
  XrResult WaitFrame(XrSession session,
                     const XrFrameWaitInfo* waitInfo,
                     XrFrameState* frameState) override;
  XrResult BeginFrame(XrSession session, const XrFrameBeginInfo* beginInfo) override;
  XrResult EndFrame(XrSession session, const XrFrameEndInfo* endInfo) override;
  XrResult CreateSwapchain(XrSession session,
                           const XrSwapchainCreateInfo* createInfo,
                           XrSwapchain* swapchain) override;
  XrResult DestroySwapchain(XrSwapchain swapchain) override;
  XrResult AcquireSwapchainImage(XrSwapchain swapchain,
                                 const XrSwapchainImageAcquireInfo* acquireInfo,
                                 uint32_t* index) override;
  XrResult WaitSwapchainImage(XrSwapchain swapchain,
                              const XrSwapchainImageWaitInfo* waitInfo) override;
  XrResult ReleaseSwapchainImage(XrSwapchain swapchain,
                                 const XrSwapchainImageReleaseInfo* releaseInfo) override;
  XrResult EnumerateSwapchainFormats(XrSession session,
                                     uint32_t capacity,
                                     uint32_t* count,
                                     int64_t* formats) override;
  XrResult EnumerateSwapchainImages(XrSwapchain swapchain,
                                    uint32_t capacity,
                                    uint32_t* count,
                                    XrSwapchainImageBaseHeader* images) override;
  XrResult GetSystem(XrInstance instance,
                     const XrSystemGetInfo* getInfo,
                     XrSystemId* systemId) override;
  XrResult CreateReferenceSpace(XrSession session,
                                const XrReferenceSpaceCreateInfo* createInfo,
                                XrSpace* space) override;
  XrResult DestroySpace(XrSpace space) override;

private:
  struct Dispatch
  {
    PFN_xrGetInstanceProcAddr getInstanceProcAddr{nullptr};
    PFN_xrCreateInstance createInstance{nullptr};
    PFN_xrDestroyInstance destroyInstance{nullptr};
    PFN_xrGetInstanceProperties getInstanceProperties{nullptr};
    PFN_xrCreateSession createSession{nullptr};
    PFN_xrDestroySession destroySession{nullptr};
    PFN_xrBeginSession beginSession{nullptr};
    PFN_xrEndSession endSession{nullptr};
    PFN_xrRequestExitSession requestExitSession{nullptr};
    PFN_xrPollEvent pollEvent{nullptr};
    PFN_xrWaitFrame waitFrame{nullptr};
    PFN_xrBeginFrame beginFrame{nullptr};
    PFN_xrEndFrame endFrame{nullptr};
    PFN_xrCreateSwapchain createSwapchain{nullptr};
    PFN_xrDestroySwapchain destroySwapchain{nullptr};
    PFN_xrAcquireSwapchainImage acquireSwapchainImage{nullptr};
    PFN_xrWaitSwapchainImage waitSwapchainImage{nullptr};
    PFN_xrReleaseSwapchainImage releaseSwapchainImage{nullptr};
    PFN_xrEnumerateSwapchainFormats enumerateSwapchainFormats{nullptr};
    PFN_xrEnumerateSwapchainImages enumerateSwapchainImages{nullptr};
    PFN_xrGetSystem getSystem{nullptr};
    PFN_xrCreateReferenceSpace createReferenceSpace{nullptr};
    PFN_xrDestroySpace destroySpace{nullptr};
  };

  void* m_library{nullptr};
  Dispatch m_fn;
};

} // namespace KODI::WINDOWING::OPENXR

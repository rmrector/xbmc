/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/IXrApi.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <string>
#include <type_traits>
#include <vector>

namespace KODI::WINDOWING::OPENXR::TEST
{

template<typename Handle>
Handle MakeHandle(uint64_t value)
{
  if constexpr (std::is_pointer_v<Handle>)
    return reinterpret_cast<Handle>(static_cast<uintptr_t>(value));
  else
    return static_cast<Handle>(value);
}

//! Records every call and returns scripted results.
class CFakeXrApi : public IXrApi
{
public:
  std::vector<std::string> calls;
  std::deque<XrEventDataBuffer> events;

  XrResult createSessionResult{XR_SUCCESS};
  XrResult beginSessionResult{XR_SUCCESS};
  XrResult waitFrameResult{XR_SUCCESS};
  XrResult beginFrameResult{XR_SUCCESS};
  XrResult endFrameResult{XR_SUCCESS};
  XrResult acquireResult{XR_SUCCESS};
  XrResult waitImageResult{XR_SUCCESS};
  XrBool32 shouldRender{XR_TRUE};
  XrTime predictedDisplayTime{1000};
  XrDuration predictedDisplayPeriod{11111111};
  uint32_t lastLayerCount{0};
  std::vector<int64_t> swapchainFormats;

  int Count(const std::string& name) const
  {
    int count = 0;
    for (const auto& call : calls)
      if (call == name)
        ++count;
    return count;
  }

  void PushSessionState(XrSessionState state)
  {
    XrEventDataBuffer buffer{XR_TYPE_EVENT_DATA_BUFFER};
    auto& changed = reinterpret_cast<XrEventDataSessionStateChanged&>(buffer);
    changed.type = XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED;
    changed.state = state;
    events.push_back(buffer);
  }

  void PushInstanceLossPending()
  {
    XrEventDataBuffer buffer{XR_TYPE_EVENT_DATA_BUFFER};
    buffer.type = XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING;
    events.push_back(buffer);
  }

  XrResult CreateSession(XrInstance, const XrSessionCreateInfo*, XrSession* session) override
  {
    calls.emplace_back("CreateSession");
    if (XR_SUCCEEDED(createSessionResult))
      *session = MakeHandle<XrSession>(++m_nextHandle);
    return createSessionResult;
  }
  XrResult DestroySession(XrSession) override
  {
    calls.emplace_back("DestroySession");
    return XR_SUCCESS;
  }
  XrResult BeginSession(XrSession, const XrSessionBeginInfo*) override
  {
    calls.emplace_back("BeginSession");
    return beginSessionResult;
  }
  XrResult EndSession(XrSession) override
  {
    calls.emplace_back("EndSession");
    return XR_SUCCESS;
  }
  XrResult RequestExitSession(XrSession) override
  {
    calls.emplace_back("RequestExitSession");
    return XR_SUCCESS;
  }
  XrResult PollEvent(XrInstance, XrEventDataBuffer* eventData) override
  {
    if (events.empty())
      return XR_EVENT_UNAVAILABLE;
    *eventData = events.front();
    events.pop_front();
    return XR_SUCCESS;
  }

  XrResult WaitFrame(XrSession, const XrFrameWaitInfo*, XrFrameState* frameState) override
  {
    calls.emplace_back("WaitFrame");
    if (XR_SUCCEEDED(waitFrameResult))
    {
      frameState->shouldRender = shouldRender;
      frameState->predictedDisplayTime = predictedDisplayTime;
      frameState->predictedDisplayPeriod = predictedDisplayPeriod;
    }
    return waitFrameResult;
  }
  XrResult BeginFrame(XrSession, const XrFrameBeginInfo*) override
  {
    calls.emplace_back("BeginFrame");
    return beginFrameResult;
  }
  XrResult EndFrame(XrSession, const XrFrameEndInfo* endInfo) override
  {
    calls.emplace_back("EndFrame");
    lastLayerCount = endInfo->layerCount;
    return endFrameResult;
  }

  XrResult CreateSwapchain(XrSession, const XrSwapchainCreateInfo*, XrSwapchain* swapchain) override
  {
    calls.emplace_back("CreateSwapchain");
    *swapchain = MakeHandle<XrSwapchain>(++m_nextHandle);
    return XR_SUCCESS;
  }
  XrResult DestroySwapchain(XrSwapchain) override
  {
    calls.emplace_back("DestroySwapchain");
    return XR_SUCCESS;
  }
  XrResult AcquireSwapchainImage(XrSwapchain,
                                 const XrSwapchainImageAcquireInfo*,
                                 uint32_t* index) override
  {
    calls.emplace_back("AcquireSwapchainImage");
    *index = 0;
    return acquireResult;
  }
  XrResult WaitSwapchainImage(XrSwapchain, const XrSwapchainImageWaitInfo*) override
  {
    calls.emplace_back("WaitSwapchainImage");
    return waitImageResult;
  }
  XrResult ReleaseSwapchainImage(XrSwapchain, const XrSwapchainImageReleaseInfo*) override
  {
    calls.emplace_back("ReleaseSwapchainImage");
    return XR_SUCCESS;
  }
  XrResult EnumerateSwapchainFormats(XrSession,
                                     uint32_t capacity,
                                     uint32_t* count,
                                     int64_t* formats) override
  {
    calls.emplace_back("EnumerateSwapchainFormats");
    *count = static_cast<uint32_t>(swapchainFormats.size());
    if (capacity == 0)
      return XR_SUCCESS;
    if (capacity < swapchainFormats.size())
      return XR_ERROR_SIZE_INSUFFICIENT;
    std::copy(swapchainFormats.begin(), swapchainFormats.end(), formats);
    return XR_SUCCESS;
  }
  XrResult EnumerateSwapchainImages(XrSwapchain,
                                    uint32_t,
                                    uint32_t* count,
                                    XrSwapchainImageBaseHeader*) override
  {
    calls.emplace_back("EnumerateSwapchainImages");
    *count = 0;
    return XR_SUCCESS;
  }
  XrResult GetSystem(XrInstance, const XrSystemGetInfo*, XrSystemId* systemId) override
  {
    calls.emplace_back("GetSystem");
    *systemId = 1;
    return XR_SUCCESS;
  }
  XrResult CreateReferenceSpace(XrSession, const XrReferenceSpaceCreateInfo*, XrSpace* space) override
  {
    calls.emplace_back("CreateReferenceSpace");
    *space = MakeHandle<XrSpace>(++m_nextHandle);
    return XR_SUCCESS;
  }
  XrResult DestroySpace(XrSpace) override
  {
    calls.emplace_back("DestroySpace");
    return XR_SUCCESS;
  }
  PFN_xrVoidFunction GetProcAddress(XrInstance, const char*) const override { return nullptr; }

private:
  uint64_t m_nextHandle{0};
};

} // namespace KODI::WINDOWING::OPENXR::TEST

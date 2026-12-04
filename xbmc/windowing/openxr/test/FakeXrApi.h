/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/core/IXrApi.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <map>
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
    XrEventDataBuffer buffer = XrStruct<XrEventDataBuffer>(XR_TYPE_EVENT_DATA_BUFFER);
    auto& changed = reinterpret_cast<XrEventDataSessionStateChanged&>(buffer);
    changed.type = XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED;
    changed.state = state;
    events.push_back(buffer);
  }

  void PushInstanceLossPending()
  {
    XrEventDataBuffer buffer = XrStruct<XrEventDataBuffer>(XR_TYPE_EVENT_DATA_BUFFER);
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
  XrResult CreateActionSpace(XrSession, const XrActionSpaceCreateInfo*, XrSpace* space) override
  {
    calls.emplace_back("CreateActionSpace");
    *space = MakeHandle<XrSpace>(++m_nextHandle);
    return XR_SUCCESS;
  }
  XrResult DestroySpace(XrSpace) override
  {
    calls.emplace_back("DestroySpace");
    return XR_SUCCESS;
  }
  XrResult LocateSpace(XrSpace, XrSpace, XrTime, XrSpaceLocation* location) override
  {
    calls.emplace_back("LocateSpace");
    location->locationFlags = spaceLocationFlags;
    return XR_SUCCESS;
  }
  XrResult LocateViews(XrSession, const XrViewLocateInfo*, XrViewState*, uint32_t, uint32_t* count,
                       XrView*) override
  {
    calls.emplace_back("LocateViews");
    *count = 0;
    return XR_SUCCESS;
  }
  XrResult GetReferenceSpaceBoundsRect(XrSession, XrReferenceSpaceType, XrExtent2Df* bounds) override
  {
    calls.emplace_back("GetReferenceSpaceBoundsRect");
    *bounds = {};
    return XR_SPACE_BOUNDS_UNAVAILABLE;
  }
  PFN_xrVoidFunction GetProcAddress(XrInstance, const char*) const override { return nullptr; }

  XrResult StringToPath(XrInstance, const char* name, XrPath* path) override
  {
    calls.emplace_back("StringToPath");
    *path = Intern(name);
    return XR_SUCCESS;
  }
  XrResult PathToString(XrInstance,
                        XrPath path,
                        uint32_t capacity,
                        uint32_t* count,
                        char* buffer) override
  {
    calls.emplace_back("PathToString");
    const auto it = m_pathNames.find(path);
    if (it == m_pathNames.end())
      return XR_ERROR_PATH_INVALID;
    return CopyOut(it->second, capacity, count, buffer);
  }
  XrResult CreateActionSet(XrInstance, const XrActionSetCreateInfo*, XrActionSet* actionSet) override
  {
    calls.emplace_back("CreateActionSet");
    *actionSet = MakeHandle<XrActionSet>(++m_nextHandle);
    return XR_SUCCESS;
  }
  XrResult DestroyActionSet(XrActionSet) override
  {
    calls.emplace_back("DestroyActionSet");
    return XR_SUCCESS;
  }
  XrResult CreateAction(XrActionSet, const XrActionCreateInfo* createInfo, XrAction* action) override
  {
    calls.emplace_back("CreateAction");
    actionNames.emplace_back(createInfo->actionName);
    *action = MakeHandle<XrAction>(++m_nextHandle);
    m_actionById[m_nextHandle] = createInfo->actionName;
    return XR_SUCCESS;
  }
  XrResult SuggestInteractionProfileBindings(
      XrInstance, const XrInteractionProfileSuggestedBinding* suggestedBindings) override
  {
    calls.emplace_back("SuggestInteractionProfileBindings");
    suggestedProfiles.push_back(m_pathNames[suggestedBindings->interactionProfile]);
    return suggestResult;
  }
  XrResult AttachSessionActionSets(XrSession, const XrSessionActionSetsAttachInfo*) override
  {
    calls.emplace_back("AttachSessionActionSets");
    return attachResult;
  }
  XrResult SyncActions(XrSession, const XrActionsSyncInfo*) override
  {
    calls.emplace_back("SyncActions");
    return XR_SUCCESS;
  }
  XrResult ApplyHapticFeedback(XrSession,
                               const XrHapticActionInfo* hapticActionInfo,
                               const XrHapticBaseHeader* hapticFeedback) override
  {
    calls.emplace_back("ApplyHapticFeedback");
    const auto* vibration = reinterpret_cast<const XrHapticVibration*>(hapticFeedback);
    haptics.push_back({ActionName(hapticActionInfo->action), vibration->amplitude,
                       static_cast<int64_t>(vibration->duration)});
    return hapticResult;
  }
  XrResult GetActionStateBoolean(XrSession,
                                 const XrActionStateGetInfo* getInfo,
                                 XrActionStateBoolean* state) override
  {
    calls.emplace_back("GetActionStateBoolean");
    const auto it = booleanStates.find(ActionName(getInfo->action));
    state->isActive = it != booleanStates.end();
    state->currentState = it != booleanStates.end() && it->second;
    return XR_SUCCESS;
  }
  XrResult GetActionStateFloat(XrSession,
                               const XrActionStateGetInfo* getInfo,
                               XrActionStateFloat* state) override
  {
    calls.emplace_back("GetActionStateFloat");
    const auto it = floatStates.find(ActionName(getInfo->action));
    state->isActive = it != floatStates.end();
    state->currentState = it != floatStates.end() ? it->second : 0.0f;
    return XR_SUCCESS;
  }
  XrResult GetActionStateVector2f(XrSession,
                                  const XrActionStateGetInfo* getInfo,
                                  XrActionStateVector2f* state) override
  {
    calls.emplace_back("GetActionStateVector2f");
    const auto it = vectorStates.find(ActionName(getInfo->action));
    state->isActive = it != vectorStates.end();
    state->currentState = it != vectorStates.end() ? it->second : XrVector2f{0.0f, 0.0f};
    return XR_SUCCESS;
  }
  XrResult GetCurrentInteractionProfile(XrSession,
                                        XrPath topLevelUserPath,
                                        XrInteractionProfileState* profile) override
  {
    calls.emplace_back("GetCurrentInteractionProfile");
    const auto it = currentProfiles.find(m_pathNames[topLevelUserPath]);
    profile->interactionProfile = it != currentProfiles.end() ? Intern(it->second) : XR_NULL_PATH;
    return XR_SUCCESS;
  }
  XrResult EnumerateBoundSourcesForAction(XrSession,
                                          const XrBoundSourcesForActionEnumerateInfo*,
                                          uint32_t capacity,
                                          uint32_t* count,
                                          XrPath* sources) override
  {
    calls.emplace_back("EnumerateBoundSourcesForAction");
    *count = static_cast<uint32_t>(boundSources.size());
    if (capacity == 0)
      return XR_SUCCESS;
    if (capacity < boundSources.size())
      return XR_ERROR_SIZE_INSUFFICIENT;
    for (size_t i = 0; i < boundSources.size(); ++i)
      sources[i] = Intern(boundSources[i]);
    return XR_SUCCESS;
  }
  XrResult GetInputSourceLocalizedName(XrSession,
                                       const XrInputSourceLocalizedNameGetInfo*,
                                       uint32_t capacity,
                                       uint32_t* count,
                                       char* buffer) override
  {
    calls.emplace_back("GetInputSourceLocalizedName");
    return CopyOut("Source", capacity, count, buffer);
  }

  struct Haptic
  {
    std::string action;
    float amplitude;
    int64_t durationNs;
  };

  XrSpaceLocationFlags spaceLocationFlags{0};
  XrResult hapticResult{XR_SUCCESS};
  //! Every pulse applied, in order.
  std::vector<Haptic> haptics;
  XrResult suggestResult{XR_SUCCESS};
  XrResult attachResult{XR_SUCCESS};
  //! Profile path suggested for each call, in order.
  std::vector<std::string> suggestedProfiles;
  std::vector<std::string> actionNames;
  //! Active interaction profile by user path.
  std::map<std::string, std::string> currentProfiles;
  //! Action state by action name; an action without an entry is inactive.
  std::map<std::string, bool> booleanStates;
  std::map<std::string, float> floatStates;
  std::map<std::string, XrVector2f> vectorStates;
  //! Sources reported as bound for every action.
  std::vector<std::string> boundSources;

private:
  std::string ActionName(XrAction action) const
  {
    const auto it = m_actionById.find(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(action)));
    return it != m_actionById.end() ? it->second : std::string{};
  }

  XrPath Intern(const std::string& name)
  {
    const auto it = m_pathIds.find(name);
    if (it != m_pathIds.end())
      return it->second;
    const XrPath path = ++m_nextPath;
    m_pathIds[name] = path;
    m_pathNames[path] = name;
    return path;
  }

  static XrResult CopyOut(const std::string& text, uint32_t capacity, uint32_t* count, char* buffer)
  {
    *count = static_cast<uint32_t>(text.size() + 1);
    if (capacity == 0)
      return XR_SUCCESS;
    if (capacity < *count)
      return XR_ERROR_SIZE_INSUFFICIENT;
    std::copy(text.begin(), text.end(), buffer);
    buffer[text.size()] = '\0';
    return XR_SUCCESS;
  }

  std::map<std::string, XrPath> m_pathIds;
  std::map<XrPath, std::string> m_pathNames;
  std::map<uint64_t, std::string> m_actionById;
  XrPath m_nextPath{0};
  uint64_t m_nextHandle{0};
};

} // namespace KODI::WINDOWING::OPENXR::TEST

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/core/IXrApi.h"

#include <string>
#include <vector>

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

#if defined(TARGET_ANDROID)
  //! The JavaVM and the activity (or application context) the Android loader is initialized with.
  void SetAndroidContext(void* vm, void* context)
  {
    m_androidVm = vm;
    m_androidContext = context;
  }
#endif

  //! Loads the loader library. Returns false when it is not installed, or on Android when it
  //! cannot be initialized with the context from SetAndroidContext().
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
  XrResult CreateActionSpace(XrSession session,
                             const XrActionSpaceCreateInfo* createInfo,
                             XrSpace* space) override;
  XrResult DestroySpace(XrSpace space) override;
  XrResult LocateSpace(XrSpace space,
                       XrSpace baseSpace,
                       XrTime time,
                       XrSpaceLocation* location) override;
  XrResult LocateViews(XrSession session,
                       const XrViewLocateInfo* locateInfo,
                       XrViewState* viewState,
                       uint32_t capacity,
                       uint32_t* count,
                       XrView* views) override;
  XrResult GetReferenceSpaceBoundsRect(XrSession session,
                                       XrReferenceSpaceType type,
                                       XrExtent2Df* bounds) override;
  XrResult StringToPath(XrInstance instance, const char* name, XrPath* path) override;
  XrResult PathToString(XrInstance instance,
                        XrPath path,
                        uint32_t capacity,
                        uint32_t* count,
                        char* buffer) override;
  XrResult CreateActionSet(XrInstance instance,
                           const XrActionSetCreateInfo* createInfo,
                           XrActionSet* actionSet) override;
  XrResult DestroyActionSet(XrActionSet actionSet) override;
  XrResult CreateAction(XrActionSet actionSet,
                        const XrActionCreateInfo* createInfo,
                        XrAction* action) override;
  XrResult SuggestInteractionProfileBindings(
      XrInstance instance, const XrInteractionProfileSuggestedBinding* suggestedBindings) override;
  XrResult AttachSessionActionSets(XrSession session,
                                   const XrSessionActionSetsAttachInfo* attachInfo) override;
  XrResult SyncActions(XrSession session, const XrActionsSyncInfo* syncInfo) override;
  XrResult GetActionStateBoolean(XrSession session,
                                 const XrActionStateGetInfo* getInfo,
                                 XrActionStateBoolean* state) override;
  XrResult GetActionStateFloat(XrSession session,
                               const XrActionStateGetInfo* getInfo,
                               XrActionStateFloat* state) override;
  XrResult GetActionStateVector2f(XrSession session,
                                  const XrActionStateGetInfo* getInfo,
                                  XrActionStateVector2f* state) override;
  XrResult ApplyHapticFeedback(XrSession session,
                               const XrHapticActionInfo* hapticActionInfo,
                               const XrHapticBaseHeader* hapticFeedback) override;
  XrResult GetCurrentInteractionProfile(XrSession session,
                                        XrPath topLevelUserPath,
                                        XrInteractionProfileState* profile) override;
  XrResult EnumerateBoundSourcesForAction(XrSession session,
                                          const XrBoundSourcesForActionEnumerateInfo* enumerateInfo,
                                          uint32_t capacity,
                                          uint32_t* count,
                                          XrPath* sources) override;
  XrResult GetInputSourceLocalizedName(XrSession session,
                                       const XrInputSourceLocalizedNameGetInfo* getInfo,
                                       uint32_t capacity,
                                       uint32_t* count,
                                       char* buffer) override;

  //! Names of the extensions the runtime offers. Needs Load() only.
  std::vector<std::string> EnumerateInstanceExtensions() const;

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
    PFN_xrCreateActionSpace createActionSpace{nullptr};
    PFN_xrDestroySpace destroySpace{nullptr};
    PFN_xrLocateSpace locateSpace{nullptr};
    PFN_xrLocateViews locateViews{nullptr};
    PFN_xrGetReferenceSpaceBoundsRect getReferenceSpaceBoundsRect{nullptr};
    PFN_xrStringToPath stringToPath{nullptr};
    PFN_xrPathToString pathToString{nullptr};
    PFN_xrCreateActionSet createActionSet{nullptr};
    PFN_xrDestroyActionSet destroyActionSet{nullptr};
    PFN_xrCreateAction createAction{nullptr};
    PFN_xrSuggestInteractionProfileBindings suggestInteractionProfileBindings{nullptr};
    PFN_xrAttachSessionActionSets attachSessionActionSets{nullptr};
    PFN_xrSyncActions syncActions{nullptr};
    PFN_xrGetActionStateBoolean getActionStateBoolean{nullptr};
    PFN_xrGetActionStateFloat getActionStateFloat{nullptr};
    PFN_xrGetActionStateVector2f getActionStateVector2f{nullptr};
    PFN_xrApplyHapticFeedback applyHapticFeedback{nullptr};
    PFN_xrGetCurrentInteractionProfile getCurrentInteractionProfile{nullptr};
    PFN_xrEnumerateBoundSourcesForAction enumerateBoundSourcesForAction{nullptr};
    PFN_xrGetInputSourceLocalizedName getInputSourceLocalizedName{nullptr};
  };

  void* m_library{nullptr};
#if defined(TARGET_ANDROID)
  void* m_androidVm{nullptr};
  void* m_androidContext{nullptr};
#endif
  Dispatch m_fn;
};

} // namespace KODI::WINDOWING::OPENXR

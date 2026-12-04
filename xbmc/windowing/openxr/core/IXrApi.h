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

//! A zeroed OpenXR structure with its type set; `T{type}` leaves the other members uninitialized
//! for the compiler's missing-field-initializers warning.
template<typename T>
constexpr T XrStruct(XrStructureType type)
{
  T value{};
  value.type = type;
  return value;
}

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
  virtual XrResult EnumerateSwapchainFormats(XrSession session,
                                             uint32_t capacity,
                                             uint32_t* count,
                                             int64_t* formats) = 0;
  virtual XrResult EnumerateSwapchainImages(XrSwapchain swapchain,
                                            uint32_t capacity,
                                            uint32_t* count,
                                            XrSwapchainImageBaseHeader* images) = 0;

  virtual XrResult GetSystem(XrInstance instance,
                             const XrSystemGetInfo* getInfo,
                             XrSystemId* systemId) = 0;
  virtual XrResult CreateReferenceSpace(XrSession session,
                                        const XrReferenceSpaceCreateInfo* createInfo,
                                        XrSpace* space) = 0;
  virtual XrResult CreateActionSpace(XrSession session,
                                     const XrActionSpaceCreateInfo* createInfo,
                                     XrSpace* space) = 0;
  virtual XrResult DestroySpace(XrSpace space) = 0;
  virtual XrResult LocateSpace(XrSpace space,
                               XrSpace baseSpace,
                               XrTime time,
                               XrSpaceLocation* location) = 0;
  virtual XrResult LocateViews(XrSession session,
                               const XrViewLocateInfo* locateInfo,
                               XrViewState* viewState,
                               uint32_t capacity,
                               uint32_t* count,
                               XrView* views) = 0;
  virtual XrResult GetReferenceSpaceBoundsRect(XrSession session,
                                               XrReferenceSpaceType type,
                                               XrExtent2Df* bounds) = 0;

  virtual XrResult StringToPath(XrInstance instance, const char* name, XrPath* path) = 0;
  virtual XrResult PathToString(XrInstance instance,
                                XrPath path,
                                uint32_t capacity,
                                uint32_t* count,
                                char* buffer) = 0;
  virtual XrResult CreateActionSet(XrInstance instance,
                                   const XrActionSetCreateInfo* createInfo,
                                   XrActionSet* actionSet) = 0;
  //! Also destroys the actions created from the set.
  virtual XrResult DestroyActionSet(XrActionSet actionSet) = 0;
  virtual XrResult CreateAction(XrActionSet actionSet,
                                const XrActionCreateInfo* createInfo,
                                XrAction* action) = 0;
  virtual XrResult SuggestInteractionProfileBindings(
      XrInstance instance, const XrInteractionProfileSuggestedBinding* suggestedBindings) = 0;
  virtual XrResult AttachSessionActionSets(XrSession session,
                                           const XrSessionActionSetsAttachInfo* attachInfo) = 0;
  virtual XrResult SyncActions(XrSession session, const XrActionsSyncInfo* syncInfo) = 0;
  virtual XrResult GetActionStateBoolean(XrSession session,
                                         const XrActionStateGetInfo* getInfo,
                                         XrActionStateBoolean* state) = 0;
  virtual XrResult GetActionStateFloat(XrSession session,
                                       const XrActionStateGetInfo* getInfo,
                                       XrActionStateFloat* state) = 0;
  virtual XrResult GetActionStateVector2f(XrSession session,
                                          const XrActionStateGetInfo* getInfo,
                                          XrActionStateVector2f* state) = 0;
  virtual XrResult ApplyHapticFeedback(XrSession session,
                                       const XrHapticActionInfo* hapticActionInfo,
                                       const XrHapticBaseHeader* hapticFeedback) = 0;
  virtual XrResult GetCurrentInteractionProfile(XrSession session,
                                                XrPath topLevelUserPath,
                                                XrInteractionProfileState* profile) = 0;
  virtual XrResult EnumerateBoundSourcesForAction(
      XrSession session,
      const XrBoundSourcesForActionEnumerateInfo* enumerateInfo,
      uint32_t capacity,
      uint32_t* count,
      XrPath* sources) = 0;
  virtual XrResult GetInputSourceLocalizedName(XrSession session,
                                               const XrInputSourceLocalizedNameGetInfo* getInfo,
                                               uint32_t capacity,
                                               uint32_t* count,
                                               char* buffer) = 0;

  //! Resolves an extension function, e.g. the graphics requirements query of a binding.
  virtual PFN_xrVoidFunction GetProcAddress(XrInstance instance, const char* name) const = 0;
};

} // namespace KODI::WINDOWING::OPENXR

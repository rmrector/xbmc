/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/core/XrApiLoader.h"

#include "utils/log.h"
#include "windowing/openxr/core/XrAndroid.h"

#if defined(TARGET_ANDROID)
#include <openxr/openxr_platform.h>
#endif

#ifdef TARGET_WINDOWS
#include <windows.h>
#else
#include <dlfcn.h>
#endif

using namespace KODI::WINDOWING::OPENXR;

namespace
{
void* OpenLoaderLibrary()
{
#ifdef TARGET_WINDOWS
  return LoadLibraryExW(L"openxr_loader.dll", nullptr, LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
#elif defined(TARGET_DARWIN)
  return dlopen("libopenxr_loader.dylib", RTLD_NOW | RTLD_LOCAL);
#elif defined(TARGET_ANDROID)
  return dlopen("libopenxr_loader.so", RTLD_NOW | RTLD_LOCAL);
#else
  return dlopen("libopenxr_loader.so.1", RTLD_NOW | RTLD_LOCAL);
#endif
}

void* FindSymbol(void* library, const char* name)
{
#ifdef TARGET_WINDOWS
  return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(library), name));
#else
  return dlsym(library, name);
#endif
}

void CloseLoaderLibrary(void* library)
{
#ifdef TARGET_WINDOWS
  FreeLibrary(static_cast<HMODULE>(library));
#else
  dlclose(library);
#endif
}

template<typename Pfn>
bool Resolve(PFN_xrGetInstanceProcAddr getProcAddr, XrInstance instance, const char* name, Pfn& fn)
{
  PFN_xrVoidFunction raw{nullptr};
  if (XR_FAILED(getProcAddr(instance, name, &raw)) || !raw)
    return false;
  fn = reinterpret_cast<Pfn>(raw);
  return true;
}

#if defined(TARGET_ANDROID)
//! The Android loader must be initialized before any other call.
bool InitializeAndroidLoader(PFN_xrGetInstanceProcAddr getProcAddr, void* vm, void* context)
{
  PFN_xrInitializeLoaderKHR initialize{nullptr};
  if (!vm || !context)
  {
    CLog::Log(LOGERROR, "OpenXR: the loader needs the JavaVM and the activity");
    return false;
  }
  if (!Resolve(getProcAddr, XR_NULL_HANDLE, "xrInitializeLoaderKHR", initialize))
  {
    CLog::Log(LOGERROR, "OpenXR: xrInitializeLoaderKHR is not available");
    return false;
  }

  XrLoaderInitInfoAndroidKHR info =
      XrStruct<XrLoaderInitInfoAndroidKHR>(XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR);
  info.applicationVM = vm;
  info.applicationContext = context;
  const XrResult result = initialize(reinterpret_cast<const XrLoaderInitInfoBaseHeaderKHR*>(&info));
  if (XR_FAILED(result))
    CLog::Log(LOGERROR, "OpenXR: xrInitializeLoaderKHR failed ({})", static_cast<int>(result));
  return XR_SUCCEEDED(result);
}
#endif
} // namespace

CXrApiLoader::~CXrApiLoader()
{
  Unload();
}

bool CXrApiLoader::Load()
{
  if (m_library)
    return true;

  m_library = OpenLoaderLibrary();
  if (!m_library)
  {
#ifndef TARGET_WINDOWS
    CLog::Log(LOGERROR, "OpenXR: cannot open the loader library: {}", dlerror());
#endif
    return false;
  }

  m_fn.getInstanceProcAddr =
      reinterpret_cast<PFN_xrGetInstanceProcAddr>(FindSymbol(m_library, "xrGetInstanceProcAddr"));
  if (!m_fn.getInstanceProcAddr ||
#if defined(TARGET_ANDROID)
      !InitializeAndroidLoader(m_fn.getInstanceProcAddr, m_androidVm, m_androidContext) ||
#endif
      !Resolve(m_fn.getInstanceProcAddr, XR_NULL_HANDLE, "xrCreateInstance", m_fn.createInstance))
  {
    CLog::Log(LOGERROR, "OpenXR: loader library opened but not usable{}",
              m_fn.getInstanceProcAddr ? " (initialization or xrCreateInstance failed)"
                                       : " (xrGetInstanceProcAddr missing)");
    Unload();
    return false;
  }
  return true;
}

void CXrApiLoader::Unload()
{
  if (m_library)
    CloseLoaderLibrary(m_library);
  m_library = nullptr;
  m_fn = {};
}

XrResult CXrApiLoader::CreateInstance(const XrInstanceCreateInfo* createInfo, XrInstance* instance)
{
  if (!m_fn.createInstance)
    return XR_ERROR_RUNTIME_UNAVAILABLE;
  return m_fn.createInstance(createInfo, instance);
}

XrResult CXrApiLoader::DestroyInstance(XrInstance instance)
{
  if (!m_fn.destroyInstance)
    return XR_ERROR_HANDLE_INVALID;
  return m_fn.destroyInstance(instance);
}

bool CXrApiLoader::BindInstance(XrInstance instance)
{
  if (!m_fn.getInstanceProcAddr)
    return false;

  const auto get = m_fn.getInstanceProcAddr;
  return Resolve(get, instance, "xrDestroyInstance", m_fn.destroyInstance) &&
         Resolve(get, instance, "xrGetInstanceProperties", m_fn.getInstanceProperties) &&
         Resolve(get, instance, "xrCreateSession", m_fn.createSession) &&
         Resolve(get, instance, "xrDestroySession", m_fn.destroySession) &&
         Resolve(get, instance, "xrBeginSession", m_fn.beginSession) &&
         Resolve(get, instance, "xrEndSession", m_fn.endSession) &&
         Resolve(get, instance, "xrRequestExitSession", m_fn.requestExitSession) &&
         Resolve(get, instance, "xrPollEvent", m_fn.pollEvent) &&
         Resolve(get, instance, "xrWaitFrame", m_fn.waitFrame) &&
         Resolve(get, instance, "xrBeginFrame", m_fn.beginFrame) &&
         Resolve(get, instance, "xrEndFrame", m_fn.endFrame) &&
         Resolve(get, instance, "xrCreateSwapchain", m_fn.createSwapchain) &&
         Resolve(get, instance, "xrDestroySwapchain", m_fn.destroySwapchain) &&
         Resolve(get, instance, "xrAcquireSwapchainImage", m_fn.acquireSwapchainImage) &&
         Resolve(get, instance, "xrWaitSwapchainImage", m_fn.waitSwapchainImage) &&
         Resolve(get, instance, "xrReleaseSwapchainImage", m_fn.releaseSwapchainImage) &&
         Resolve(get, instance, "xrEnumerateSwapchainFormats", m_fn.enumerateSwapchainFormats) &&
         Resolve(get, instance, "xrEnumerateSwapchainImages", m_fn.enumerateSwapchainImages) &&
         Resolve(get, instance, "xrGetSystem", m_fn.getSystem) &&
         Resolve(get, instance, "xrCreateReferenceSpace", m_fn.createReferenceSpace) &&
         Resolve(get, instance, "xrCreateActionSpace", m_fn.createActionSpace) &&
         Resolve(get, instance, "xrDestroySpace", m_fn.destroySpace) &&
         Resolve(get, instance, "xrLocateSpace", m_fn.locateSpace) &&
         Resolve(get, instance, "xrLocateViews", m_fn.locateViews) &&
         Resolve(get, instance, "xrGetReferenceSpaceBoundsRect",
                 m_fn.getReferenceSpaceBoundsRect) &&
         Resolve(get, instance, "xrStringToPath", m_fn.stringToPath) &&
         Resolve(get, instance, "xrPathToString", m_fn.pathToString) &&
         Resolve(get, instance, "xrCreateActionSet", m_fn.createActionSet) &&
         Resolve(get, instance, "xrDestroyActionSet", m_fn.destroyActionSet) &&
         Resolve(get, instance, "xrCreateAction", m_fn.createAction) &&
         Resolve(get, instance, "xrSuggestInteractionProfileBindings",
                 m_fn.suggestInteractionProfileBindings) &&
         Resolve(get, instance, "xrAttachSessionActionSets", m_fn.attachSessionActionSets) &&
         Resolve(get, instance, "xrSyncActions", m_fn.syncActions) &&
         Resolve(get, instance, "xrGetActionStateBoolean", m_fn.getActionStateBoolean) &&
         Resolve(get, instance, "xrGetActionStateFloat", m_fn.getActionStateFloat) &&
         Resolve(get, instance, "xrGetActionStateVector2f", m_fn.getActionStateVector2f) &&
         Resolve(get, instance, "xrApplyHapticFeedback", m_fn.applyHapticFeedback) &&
         Resolve(get, instance, "xrGetCurrentInteractionProfile",
                 m_fn.getCurrentInteractionProfile) &&
         Resolve(get, instance, "xrEnumerateBoundSourcesForAction",
                 m_fn.enumerateBoundSourcesForAction) &&
         Resolve(get, instance, "xrGetInputSourceLocalizedName", m_fn.getInputSourceLocalizedName);
}

std::vector<std::string> CXrApiLoader::EnumerateInstanceExtensions() const
{
  PFN_xrEnumerateInstanceExtensionProperties enumerate{nullptr};
  if (!m_fn.getInstanceProcAddr ||
      !Resolve(m_fn.getInstanceProcAddr, XR_NULL_HANDLE, "xrEnumerateInstanceExtensionProperties",
               enumerate))
    return {};

  uint32_t count = 0;
  if (XR_FAILED(enumerate(nullptr, 0, &count, nullptr)) || count == 0)
    return {};

  std::vector<XrExtensionProperties> props(count, XrStruct<XrExtensionProperties>(XR_TYPE_EXTENSION_PROPERTIES));
  if (XR_FAILED(enumerate(nullptr, count, &count, props.data())))
    return {};

  std::vector<std::string> names;
  for (uint32_t i = 0; i < count; ++i)
    names.emplace_back(props[i].extensionName);
  return names;
}

PFN_xrVoidFunction CXrApiLoader::GetProcAddress(XrInstance instance, const char* name) const
{
  PFN_xrVoidFunction fn{nullptr};
  if (!m_fn.getInstanceProcAddr || XR_FAILED(m_fn.getInstanceProcAddr(instance, name, &fn)))
    return nullptr;
  return fn;
}

XrResult CXrApiLoader::GetInstanceProperties(XrInstance instance, XrInstanceProperties* properties)
{
  if (!m_fn.getInstanceProperties)
    return XR_ERROR_HANDLE_INVALID;
  return m_fn.getInstanceProperties(instance, properties);
}

XrResult CXrApiLoader::CreateSession(XrInstance instance,
                                     const XrSessionCreateInfo* createInfo,
                                     XrSession* session)
{
  return m_fn.createSession(instance, createInfo, session);
}

XrResult CXrApiLoader::DestroySession(XrSession session)
{
  return m_fn.destroySession(session);
}

XrResult CXrApiLoader::BeginSession(XrSession session, const XrSessionBeginInfo* beginInfo)
{
  return m_fn.beginSession(session, beginInfo);
}

XrResult CXrApiLoader::EndSession(XrSession session)
{
  return m_fn.endSession(session);
}

XrResult CXrApiLoader::RequestExitSession(XrSession session)
{
  return m_fn.requestExitSession(session);
}

XrResult CXrApiLoader::PollEvent(XrInstance instance, XrEventDataBuffer* eventData)
{
  return m_fn.pollEvent(instance, eventData);
}

XrResult CXrApiLoader::WaitFrame(XrSession session,
                                 const XrFrameWaitInfo* waitInfo,
                                 XrFrameState* frameState)
{
  return m_fn.waitFrame(session, waitInfo, frameState);
}

XrResult CXrApiLoader::BeginFrame(XrSession session, const XrFrameBeginInfo* beginInfo)
{
  return m_fn.beginFrame(session, beginInfo);
}

XrResult CXrApiLoader::EndFrame(XrSession session, const XrFrameEndInfo* endInfo)
{
  return m_fn.endFrame(session, endInfo);
}

XrResult CXrApiLoader::CreateSwapchain(XrSession session,
                                       const XrSwapchainCreateInfo* createInfo,
                                       XrSwapchain* swapchain)
{
  return m_fn.createSwapchain(session, createInfo, swapchain);
}

XrResult CXrApiLoader::DestroySwapchain(XrSwapchain swapchain)
{
  return m_fn.destroySwapchain(swapchain);
}

XrResult CXrApiLoader::AcquireSwapchainImage(XrSwapchain swapchain,
                                             const XrSwapchainImageAcquireInfo* acquireInfo,
                                             uint32_t* index)
{
  return m_fn.acquireSwapchainImage(swapchain, acquireInfo, index);
}

XrResult CXrApiLoader::WaitSwapchainImage(XrSwapchain swapchain,
                                          const XrSwapchainImageWaitInfo* waitInfo)
{
  return m_fn.waitSwapchainImage(swapchain, waitInfo);
}

XrResult CXrApiLoader::ReleaseSwapchainImage(XrSwapchain swapchain,
                                             const XrSwapchainImageReleaseInfo* releaseInfo)
{
  return m_fn.releaseSwapchainImage(swapchain, releaseInfo);
}

XrResult CXrApiLoader::EnumerateSwapchainFormats(XrSession session,
                                                 uint32_t capacity,
                                                 uint32_t* count,
                                                 int64_t* formats)
{
  return m_fn.enumerateSwapchainFormats(session, capacity, count, formats);
}

XrResult CXrApiLoader::EnumerateSwapchainImages(XrSwapchain swapchain,
                                                uint32_t capacity,
                                                uint32_t* count,
                                                XrSwapchainImageBaseHeader* images)
{
  return m_fn.enumerateSwapchainImages(swapchain, capacity, count, images);
}

XrResult CXrApiLoader::GetSystem(XrInstance instance,
                                 const XrSystemGetInfo* getInfo,
                                 XrSystemId* systemId)
{
  return m_fn.getSystem(instance, getInfo, systemId);
}

XrResult CXrApiLoader::CreateReferenceSpace(XrSession session,
                                            const XrReferenceSpaceCreateInfo* createInfo,
                                            XrSpace* space)
{
  return m_fn.createReferenceSpace(session, createInfo, space);
}

XrResult CXrApiLoader::CreateActionSpace(XrSession session,
                                         const XrActionSpaceCreateInfo* createInfo,
                                         XrSpace* space)
{
  return m_fn.createActionSpace(session, createInfo, space);
}

XrResult CXrApiLoader::DestroySpace(XrSpace space)
{
  return m_fn.destroySpace(space);
}

XrResult CXrApiLoader::LocateSpace(XrSpace space,
                                   XrSpace baseSpace,
                                   XrTime time,
                                   XrSpaceLocation* location)
{
  return m_fn.locateSpace(space, baseSpace, time, location);
}

XrResult CXrApiLoader::LocateViews(XrSession session,
                                   const XrViewLocateInfo* locateInfo,
                                   XrViewState* viewState,
                                   uint32_t capacity,
                                   uint32_t* count,
                                   XrView* views)
{
  return m_fn.locateViews(session, locateInfo, viewState, capacity, count, views);
}

XrResult CXrApiLoader::GetReferenceSpaceBoundsRect(XrSession session,
                                                   XrReferenceSpaceType type,
                                                   XrExtent2Df* bounds)
{
  return m_fn.getReferenceSpaceBoundsRect(session, type, bounds);
}

XrResult CXrApiLoader::StringToPath(XrInstance instance, const char* name, XrPath* path)
{
  return m_fn.stringToPath(instance, name, path);
}

XrResult CXrApiLoader::PathToString(
    XrInstance instance, XrPath path, uint32_t capacity, uint32_t* count, char* buffer)
{
  return m_fn.pathToString(instance, path, capacity, count, buffer);
}

XrResult CXrApiLoader::CreateActionSet(XrInstance instance,
                                       const XrActionSetCreateInfo* createInfo,
                                       XrActionSet* actionSet)
{
  return m_fn.createActionSet(instance, createInfo, actionSet);
}

XrResult CXrApiLoader::DestroyActionSet(XrActionSet actionSet)
{
  return m_fn.destroyActionSet(actionSet);
}

XrResult CXrApiLoader::CreateAction(XrActionSet actionSet,
                                    const XrActionCreateInfo* createInfo,
                                    XrAction* action)
{
  return m_fn.createAction(actionSet, createInfo, action);
}

XrResult CXrApiLoader::SuggestInteractionProfileBindings(
    XrInstance instance, const XrInteractionProfileSuggestedBinding* suggestedBindings)
{
  return m_fn.suggestInteractionProfileBindings(instance, suggestedBindings);
}

XrResult CXrApiLoader::AttachSessionActionSets(XrSession session,
                                               const XrSessionActionSetsAttachInfo* attachInfo)
{
  return m_fn.attachSessionActionSets(session, attachInfo);
}

XrResult CXrApiLoader::SyncActions(XrSession session, const XrActionsSyncInfo* syncInfo)
{
  return m_fn.syncActions(session, syncInfo);
}

XrResult CXrApiLoader::ApplyHapticFeedback(XrSession session,
                                           const XrHapticActionInfo* hapticActionInfo,
                                           const XrHapticBaseHeader* hapticFeedback)
{
  return m_fn.applyHapticFeedback(session, hapticActionInfo, hapticFeedback);
}

XrResult CXrApiLoader::GetActionStateBoolean(XrSession session,
                                             const XrActionStateGetInfo* getInfo,
                                             XrActionStateBoolean* state)
{
  return m_fn.getActionStateBoolean(session, getInfo, state);
}

XrResult CXrApiLoader::GetActionStateFloat(XrSession session,
                                           const XrActionStateGetInfo* getInfo,
                                           XrActionStateFloat* state)
{
  return m_fn.getActionStateFloat(session, getInfo, state);
}

XrResult CXrApiLoader::GetActionStateVector2f(XrSession session,
                                              const XrActionStateGetInfo* getInfo,
                                              XrActionStateVector2f* state)
{
  return m_fn.getActionStateVector2f(session, getInfo, state);
}

XrResult CXrApiLoader::GetCurrentInteractionProfile(XrSession session,
                                                    XrPath topLevelUserPath,
                                                    XrInteractionProfileState* profile)
{
  return m_fn.getCurrentInteractionProfile(session, topLevelUserPath, profile);
}

XrResult CXrApiLoader::EnumerateBoundSourcesForAction(
    XrSession session,
    const XrBoundSourcesForActionEnumerateInfo* enumerateInfo,
    uint32_t capacity,
    uint32_t* count,
    XrPath* sources)
{
  return m_fn.enumerateBoundSourcesForAction(session, enumerateInfo, capacity, count, sources);
}

XrResult CXrApiLoader::GetInputSourceLocalizedName(XrSession session,
                                                   const XrInputSourceLocalizedNameGetInfo* getInfo,
                                                   uint32_t capacity,
                                                   uint32_t* count,
                                                   char* buffer)
{
  return m_fn.getInputSourceLocalizedName(session, getInfo, capacity, count, buffer);
}

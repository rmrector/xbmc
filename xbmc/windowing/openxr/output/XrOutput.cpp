/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrOutput.h"

#include "utils/StringUtils.h"
#include "utils/TimeUtils.h"
#include "utils/log.h"
#include "windowing/openxr/core/XrAndroid.h"
#include "windowing/openxr/input/XrBindingsFile.h"
#include "windowing/openxr/overlays/XrPanelVisibility.h"

#if defined(TARGET_ANDROID)
#include <openxr/openxr_platform.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstring>

namespace KODI::WINDOWING::OPENXR
{

bool CXrOutput::Initialize()
{
  if (!m_loader.Load())
  {
    CLog::Log(LOGERROR, "OpenXR: loader not found or not initialized");
    return false;
  }

  m_enabledExtensions = {GetBinding().RequiredExtension()};
  const std::vector<std::string> supported = m_loader.EnumerateInstanceExtensions();
  LogLoaderInfo(m_loader);
  std::vector<std::string> optional = OptionalExtensions();
  for (std::string& name : GetRequiredExtensions(LoadBindingProfiles()))
    optional.emplace_back(std::move(name));
  optional.emplace_back(XR_EXT_LOCAL_FLOOR_EXTENSION_NAME);
  optional.emplace_back(XR_FB_DISPLAY_REFRESH_RATE_EXTENSION_NAME);
  optional.emplace_back(XR_KHR_COMPOSITION_LAYER_CYLINDER_EXTENSION_NAME);
  for (const std::string& name : optional)
  {
    if (std::ranges::find(supported, name) != supported.end())
      m_enabledExtensions.emplace_back(name);
  }
#if defined(TARGET_ANDROID)
  m_enabledExtensions.emplace_back(XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME);
#endif
  CLog::Log(LOGINFO, "OpenXR: enabling {}", StringUtils::Join(m_enabledExtensions, ", "));

  std::vector<const char*> extensionNames;
  for (const std::string& name : m_enabledExtensions)
    extensionNames.push_back(name.c_str());

  XrInstanceCreateInfo createInfo = XrStruct<XrInstanceCreateInfo>(XR_TYPE_INSTANCE_CREATE_INFO);
  std::strncpy(createInfo.applicationInfo.applicationName, "Kodi",
               XR_MAX_APPLICATION_NAME_SIZE - 1);
  createInfo.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 0);
  createInfo.enabledExtensionCount = static_cast<uint32_t>(extensionNames.size());
  createInfo.enabledExtensionNames = extensionNames.data();
#if defined(TARGET_ANDROID)
  XrInstanceCreateInfoAndroidKHR androidInfo =
      XrStruct<XrInstanceCreateInfoAndroidKHR>(XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR);
  androidInfo.applicationVM = m_androidVm;
  androidInfo.applicationActivity = m_androidActivity;
  createInfo.next = &androidInfo;
#endif

  XrResult result = m_loader.CreateInstance(&createInfo, &m_instance);
  if (XR_FAILED(result) || !m_loader.BindInstance(m_instance))
  {
    CLog::Log(LOGERROR, "OpenXR: unable to create an instance ({})", static_cast<int>(result));
    Shutdown();
    return false;
  }

  OnInstanceCreated();

  XrSystemGetInfo systemInfo = XrStruct<XrSystemGetInfo>(XR_TYPE_SYSTEM_GET_INFO);
  systemInfo.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
  result = m_loader.GetSystem(m_instance, &systemInfo, &m_systemId);
  if (XR_FAILED(result))
  {
    CLog::Log(LOGERROR, "OpenXR: no headset available ({})", static_cast<int>(result));
    Shutdown();
    return false;
  }

  LogRuntimeInfo(m_loader, m_instance, m_systemId);
  m_runtimeInfo = QueryRuntimeInfo(m_loader, m_instance, m_systemId);
  m_alphaBlendSupported =
      KODI::WINDOWING::OPENXR::SupportsAlphaBlend(m_loader, m_instance, m_systemId);

  result = QueryGraphicsRequirements();
  if (XR_FAILED(result))
  {
    CLog::Log(LOGERROR, "OpenXR: unable to query the graphics requirements ({})",
              static_cast<int>(result));
    Shutdown();
    return false;
  }

  return true;
}

bool CXrOutput::CreateSession()
{
  if (m_instance == XR_NULL_HANDLE)
    return false;

  XrSessionCreateInfo sessionInfo = XrStruct<XrSessionCreateInfo>(XR_TYPE_SESSION_CREATE_INFO);
  sessionInfo.next = GetBinding().SessionBinding();
  sessionInfo.systemId = m_systemId;

  m_session = std::make_unique<CXrSession>(m_loader, m_instance);
  XrResult result = m_session->Create(sessionInfo);
  if (XR_FAILED(result))
  {
    CLog::Log(LOGERROR, "OpenXR: unable to create a session ({})", static_cast<int>(result));
    m_session.reset();
    return false;
  }

  XrReferenceSpaceCreateInfo spaceInfo = XrStruct<XrReferenceSpaceCreateInfo>(XR_TYPE_REFERENCE_SPACE_CREATE_INFO);
  spaceInfo.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
  spaceInfo.poseInReferenceSpace.orientation.w = 1.0f;
  result = m_loader.CreateReferenceSpace(m_session->Get(), &spaceInfo, &m_space);
  if (XR_FAILED(result))
  {
    CLog::Log(LOGERROR, "OpenXR: unable to create a reference space ({})",
              static_cast<int>(result));
    DestroySession();
    return false;
  }

  const auto createOptionalSpace = [this](XrReferenceSpaceType type)
  {
    XrReferenceSpaceCreateInfo info = XrStruct<XrReferenceSpaceCreateInfo>(XR_TYPE_REFERENCE_SPACE_CREATE_INFO);
    info.referenceSpaceType = type;
    info.poseInReferenceSpace.orientation.w = 1.0f;
    XrSpace space = XR_NULL_HANDLE;
    return XR_SUCCEEDED(m_loader.CreateReferenceSpace(m_session->Get(), &info, &space))
               ? space
               : XR_NULL_HANDLE;
  };
  m_viewSpace = createOptionalSpace(XR_REFERENCE_SPACE_TYPE_VIEW);
  if (IsExtensionEnabled(XR_EXT_LOCAL_FLOOR_EXTENSION_NAME))
    m_floorSpace = createOptionalSpace(XR_REFERENCE_SPACE_TYPE_LOCAL_FLOOR);
  UpdateStageBounds();

  m_input =std::make_unique<CXrInput>(m_loader, m_instance, m_session->Get());
  m_input->Initialize(m_enabledExtensions, LoadBindingProfiles());
  m_session->SetEventObserver(
      [this](const XrEventDataBuffer& event)
      {
        if (event.type == XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED && m_input)
          m_input->LogBindings();
        else if (event.type == XR_TYPE_EVENT_DATA_DISPLAY_REFRESH_RATE_CHANGED_FB)
        {
          const auto& change =
              reinterpret_cast<const XrEventDataDisplayRefreshRateChangedFB&>(event);
          CLog::Log(LOGINFO, "OpenXR: display rate {:.1f} Hz -> {:.1f} Hz",
                    change.fromDisplayRefreshRate, change.toDisplayRefreshRate);
        }
        else if (event.type == XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING ||
                 event.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED)
          UpdateStageBounds();
      });

  QueryRefreshRates();

  CLog::Log(LOGINFO, "OpenXR: session created");
  return true;
}

void CXrOutput::QueryRefreshRates()
{
  m_requestRefreshRate = nullptr;
  m_refreshRates.clear();
  if (!IsExtensionEnabled(XR_FB_DISPLAY_REFRESH_RATE_EXTENSION_NAME))
    return;

  const auto enumerate = reinterpret_cast<PFN_xrEnumerateDisplayRefreshRatesFB>(
      m_loader.GetProcAddress(m_instance, "xrEnumerateDisplayRefreshRatesFB"));
  const auto request = reinterpret_cast<PFN_xrRequestDisplayRefreshRateFB>(
      m_loader.GetProcAddress(m_instance, "xrRequestDisplayRefreshRateFB"));
  if (!enumerate || !request)
    return;

  uint32_t count = 0;
  if (XR_FAILED(enumerate(m_session->Get(), 0, &count, nullptr)) || count == 0)
    return;

  std::vector<float> rates(count);
  if (XR_FAILED(enumerate(m_session->Get(), count, &count, rates.data())))
    return;
  rates.resize(count);

  m_requestRefreshRate = request;
  m_refreshRates = std::move(rates);

  std::vector<std::string> names;
  for (const float rate : m_refreshRates)
    names.push_back(StringUtils::Format("{:.0f}", rate));
  CLog::Log(LOGINFO, "OpenXR: display rates {} Hz", StringUtils::Join(names, ", "));
}

bool CXrOutput::RequestRefreshRate(float hz)
{
  if (!m_requestRefreshRate || !IsSessionCreated())
    return false;

  const XrResult result = m_requestRefreshRate(m_session->Get(), hz);
  if (XR_FAILED(result))
  {
    CLog::Log(LOGWARNING, "OpenXR: display rate {:.1f} Hz refused ({})", hz,
              static_cast<int>(result));
    return false;
  }

  CLog::Log(LOGINFO, "OpenXR: display rate {:.1f} Hz requested", hz);
  return true;
}

bool CXrOutput::IsExtensionEnabled(const char* name) const
{
  return std::ranges::find(m_enabledExtensions, std::string(name)) != m_enabledExtensions.end();
}

bool CXrOutput::IsSessionLost() const
{
  return m_session && m_session->GetState().IsSessionLost();
}

bool CXrOutput::IsInstanceLossPending() const
{
  return m_session && m_session->GetState().IsInstanceLossPending();
}

bool CXrOutput::CanRecover() const
{
  if (!m_session || m_session->IsCreated() || m_session->GetState().IsExiting())
    return false;
  return IsSessionLost() || IsInstanceLossPending();
}

XrDebugStats CXrOutput::GetDebugStats() const
{
  XrDebugStats stats;
  stats.runtime = m_runtimeInfo.runtime;
  stats.system = m_runtimeInfo.system;
  stats.viewWidth = m_runtimeInfo.viewWidth;
  stats.viewHeight = m_runtimeInfo.viewHeight;
  if (m_session)
    stats.sessionState = m_session->GetState().GetState();
  stats.ipdMm = m_halfIpd * 2000.0f;
  const EyeImages& gui = m_layers[static_cast<size_t>(XrLayerKind::GUI)].eyes[0];
  stats.guiWidth = gui.width;
  stats.guiHeight = gui.height;
  stats.layers = m_visibleLayers;

  stats.space = m_spaceInfo;
  stats.stage = m_stageInfo;
  stats.headsetPpd = ComputeViewPixelsPerDegree(m_runtimeInfo.viewWidth, m_leftFov);

  // The video layer sits at the screen distance; before it has an image the GUI layer stands in.
  const XrPlacement placement = m_placement;
  const EyeImages& video = m_layers[static_cast<size_t>(XrLayerKind::VIDEO)].eyes[0];
  const bool showsVideo = video.width > 0;
  const float layerDistance =
      placement.screenDistance - (showsVideo ? 0.0f : placement.layerOffsets.gui);
  stats.screenAngle = ComputeScreenAngleDegrees(placement.screenWidth, placement.screenDistance);
  stats.layerPpd = ComputeQuadPixelsPerDegree(showsVideo ? video.width : gui.width,
                                              placement.screenWidth, layerDistance);
  return stats;
}

void CXrOutput::DestroySession()
{
  if (!m_session)
    return;

  m_input.reset();
  for (auto& layer : m_layers)
    layer = Layer{};
  for (XrSpace* space : {&m_space, &m_viewSpace, &m_floorSpace})
  {
    if (*space != XR_NULL_HANDLE)
      m_loader.DestroySpace(*space);
    *space = XR_NULL_HANDLE;
  }
  m_session.reset();
}

void CXrOutput::Shutdown()
{
  DestroySession();
  if (m_instance != XR_NULL_HANDLE)
    m_loader.DestroyInstance(m_instance);
  m_instance = XR_NULL_HANDLE;
  m_loader.Unload();
}

void CXrOutput::ReleaseSessionChildren()
{
  // The runtime destroys swapchains and spaces together with their session.
  m_input.reset();
  for (auto& layer : m_layers)
  {
    for (auto& eye : layer.eyes)
    {
      if (eye.swapchain)
        eye.swapchain->Abandon();
    }
    layer = Layer{};
  }
  m_space = XR_NULL_HANDLE;
  m_viewSpace = XR_NULL_HANDLE;
  m_floorSpace = XR_NULL_HANDLE;
}

void CXrOutput::ProcessEvents()
{
  if (!m_session)
    return;

  const bool wasRunning = IsRunning();
  m_session->ProcessEvents();
  if (wasRunning != IsRunning())
    CLog::Log(LOGINFO, "OpenXR: session {}", IsRunning() ? "running" : "stopped");
  if (!m_session->IsCreated())
  {
    CLog::Log(LOGINFO, "OpenXR: session ended");
    ReleaseSessionChildren();
  }

  if (m_input && m_session->IsCreated() && m_session->GetState().IsFocused())
  {
    m_input->Sync();
    if (m_inputCallback)
      m_inputCallback(m_input->ReadState(),
                      {LocatePointer(XrHand::RIGHT), LocatePointer(XrHand::LEFT)});
    m_inputDelivered = true;
  }
  else if (m_inputDelivered)
  {
    if (m_inputCallback)
      m_inputCallback({}, {});
    m_inputDelivered = false;
  }
}

void CXrOutput::Pulse(XrHand hand, const XrHapticPulse& pulse)
{
  if (m_input)
    m_input->Pulse(hand, pulse);
}

void CXrOutput::KeepAlive()
{
  if (!m_session)
    return;

  m_session->ProcessEvents();
  if (!m_session->IsCreated())
  {
    ReleaseSessionChildren();
    return;
  }
  SubmitFrame();
}

bool CXrOutput::CreateSwapchain(XrLayerKind kind, int eye, int width, int height)
{
  uint32_t count = 0;
  XrResult result = m_loader.EnumerateSwapchainFormats(m_session->Get(), 0, &count, nullptr);
  if (XR_FAILED(result) || count == 0)
    return false;

  std::vector<int64_t> formats(count);
  result = m_loader.EnumerateSwapchainFormats(m_session->Get(), count, &count, formats.data());
  if (XR_FAILED(result))
    return false;

  const int64_t format = GetBinding().ChooseSwapchainFormat(formats);
  if (format == 0)
  {
    CLog::Log(LOGERROR, "OpenXR: the runtime offers no usable swapchain format");
    return false;
  }

  XrSwapchainCreateInfo info = XrStruct<XrSwapchainCreateInfo>(XR_TYPE_SWAPCHAIN_CREATE_INFO);
  info.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
  info.format = format;
  info.sampleCount = 1;
  info.width = static_cast<uint32_t>(width);
  info.height = static_cast<uint32_t>(height);
  info.faceCount = 1;
  info.arraySize = 1;
  info.mipCount = 1;

  auto swapchain = std::make_unique<CXrSwapchain>(m_loader);
  if (XR_FAILED(swapchain->Create(m_session->Get(), info)))
    return false;

  std::vector<XrImageHandle> images;
  if (XR_FAILED(GetBinding().EnumerateImages(m_loader, swapchain->Get(), images)) ||
      images.empty())
    return false;

  EyeImages& target = m_layers[static_cast<size_t>(kind)].eyes[eye];
  target.swapchain = std::move(swapchain);
  target.images = std::move(images);
  target.format = format;
  target.width = width;
  target.height = height;
  target.hasImage = false;
  CLog::Log(LOGINFO, "OpenXR: layer {} eye {} swapchain {}x{}, format {}, {} images",
            static_cast<int>(kind), eye, width, height, format, target.images.size());
  return true;
}

bool CXrOutput::AcquireImage(XrLayerKind kind,
                             int eye,
                             int width,
                             int height,
                             XrImageHandle& image,
                             int64_t& format)
{
  if (!IsRunning())
    return false;

  EyeImages& target = m_layers[static_cast<size_t>(kind)].eyes[eye];
  if (!target.swapchain || width != target.width || height != target.height)
  {
    target.swapchain.reset();
    if (!CreateSwapchain(kind, eye, width, height))
      return false;
  }

  uint32_t index = 0;
  if (XR_FAILED(target.swapchain->Acquire(index)) || index >= target.images.size())
    return false;

  image = target.images[index];
  format = target.format;
  return true;
}

void CXrOutput::ReleaseImage(XrLayerKind kind, int eye)
{
  EyeImages& target = m_layers[static_cast<size_t>(kind)].eyes[eye];
  if (target.swapchain && target.swapchain->IsAcquired() && XR_SUCCEEDED(target.swapchain->Release()))
    target.hasImage = true;
}

void CXrOutput::SetLayerVisible(XrLayerKind kind, bool visible, bool perEye)
{
  Layer& layer = m_layers[static_cast<size_t>(kind)];
  layer.visible = visible;
  layer.perEye = perEye;
}

void CXrOutput::SetVideoRect(float x, float y, float width, float height)
{
  m_layers[static_cast<size_t>(XrLayerKind::VIDEO)].picture = {
      {static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y))},
      {static_cast<int>(std::lround(width)), static_cast<int>(std::lround(height))}};
}

float CXrOutput::GetGuiShiftPixels(float depth, int guiWidth) const
{
  const XrPlacement placement = m_placement;
  return ComputeGuiShiftPixels(
      depth, {m_halfIpd, placement.screenWidth, guiWidth, placement.depthComfort});
}

void CXrOutput::UpdateEyeSeparation(XrTime displayTime)
{
  XrViewLocateInfo info = XrStruct<XrViewLocateInfo>(XR_TYPE_VIEW_LOCATE_INFO);
  info.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
  info.displayTime = displayTime;
  info.space = m_space;

  XrViewState state = XrStruct<XrViewState>(XR_TYPE_VIEW_STATE);
  std::array<XrView, 2> views{XrStruct<XrView>(XR_TYPE_VIEW), XrStruct<XrView>(XR_TYPE_VIEW)};
  uint32_t count = 0;
  m_viewsValid = false;
  if (XR_FAILED(m_loader.LocateViews(m_session->Get(), &info, &state, 2, &count, views.data())) ||
      count != 2 || !(state.viewStateFlags & XR_VIEW_STATE_POSITION_VALID_BIT))
    return;

  m_views = views;
  m_viewsValid = (state.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT) != 0;
  const float halfIpd = ComputeHalfIpd(views);
  if (halfIpd > 0.0f)
    m_halfIpd = halfIpd;
  m_leftFov = views[0].fov;
}

void CXrOutput::UpdateSpaceInfo(XrTime displayTime)
{
  XrSpaceInfo info;

  XrSpaceLocation head = XrStruct<XrSpaceLocation>(XR_TYPE_SPACE_LOCATION);
  if (m_viewSpace != XR_NULL_HANDLE &&
      XR_SUCCEEDED(m_loader.LocateSpace(m_viewSpace, m_space, displayTime, &head)))
  {
    info.positionTracking = ClassifyTracking(head.locationFlags, XR_SPACE_LOCATION_POSITION_VALID_BIT,
                                             XR_SPACE_LOCATION_POSITION_TRACKED_BIT);
    info.rotationTracking =
        ClassifyTracking(head.locationFlags, XR_SPACE_LOCATION_ORIENTATION_VALID_BIT,
                         XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT);
    info.headKnown = info.positionTracking != XrTracking::NONE;
    info.headPosition = head.pose.position;
    info.headYaw = ComputeYawDegrees(head.pose.orientation);
  }

  // The floor space's origin is on the floor below the LOCAL origin.
  XrSpaceLocation floor = XrStruct<XrSpaceLocation>(XR_TYPE_SPACE_LOCATION);
  if (m_floorSpace != XR_NULL_HANDLE &&
      XR_SUCCEEDED(m_loader.LocateSpace(m_floorSpace, m_space, displayTime, &floor)) &&
      (floor.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT))
  {
    info.floorKnown = true;
    info.originAboveFloor = -floor.pose.position.y;
  }

  m_spaceInfo = info;
}

void CXrOutput::UpdateStageBounds()
{
  if (!m_session || !m_session->IsCreated())
    return;

  XrExtent2Df extent{};
  const XrResult result = m_loader.GetReferenceSpaceBoundsRect(
      m_session->Get(), XR_REFERENCE_SPACE_TYPE_STAGE, &extent);
  m_stageInfo = ClassifyStageBounds(result, extent);
}

bool CXrOutput::IsTracked(XrSpace space, XrTime time)
{
  if (space == XR_NULL_HANDLE)
    return false;

  constexpr XrSpaceLocationFlags VALID =
      XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
  XrSpaceLocation location = XrStruct<XrSpaceLocation>(XR_TYPE_SPACE_LOCATION);
  return XR_SUCCEEDED(m_loader.LocateSpace(space, m_space, time, &location)) &&
         (location.locationFlags & VALID) == VALID;
}

float CXrOutput::ComputeOpacityInHead(XrSpace space,
                                      const XrPosef& quadPose,
                                      XrTime time,
                                      float turnScale)
{
  if (m_viewSpace == XR_NULL_HANDLE)
    return 1.0f;

  XrSpaceLocation location = XrStruct<XrSpaceLocation>(XR_TYPE_SPACE_LOCATION);
  constexpr XrSpaceLocationFlags VALID =
      XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
  if (XR_FAILED(m_loader.LocateSpace(space, m_viewSpace, time, &location)) ||
      (location.locationFlags & VALID) != VALID)
    return 1.0f;
  return ComputePanelOpacity(ComposePoses(location.pose, quadPose), turnScale);
}

std::optional<XrPosef> CXrOutput::LocatePointer(XrHand pointing)
{
  const bool left = pointing == XrHand::LEFT;
  const XrSpace aim = m_input->GetPoseSpace(left ? XrPose::LEFT_AIM : XrPose::RIGHT_AIM);
  const XrSpace grip = m_input->GetPoseSpace(left ? XrPose::RIGHT_GRIP : XrPose::LEFT_GRIP);
  const XrTime time = m_lastDisplayTime;
  if (aim == XR_NULL_HANDLE || grip == XR_NULL_HANDLE || time == 0)
    return std::nullopt;

  constexpr XrSpaceLocationFlags VALID =
      XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
  XrSpaceLocation location = XrStruct<XrSpaceLocation>(XR_TYPE_SPACE_LOCATION);
  if (XR_FAILED(m_loader.LocateSpace(aim, grip, time, &location)) ||
      (location.locationFlags & VALID) != VALID)
    return std::nullopt;
  return location.pose;
}

void CXrOutput::SubmitFrame()
{
  if (!m_session)
    return;

  if (!m_loggedFirstFrame && m_layers[static_cast<size_t>(XrLayerKind::GUI)].eyes[0].hasImage)
  {
    CLog::Log(LOGINFO, "OpenXR: submitting the first frame");
    m_loggedFirstFrame = true;
  }

  const XrPlacement placement = m_placement;
  const bool cylinderSupported = IsExtensionEnabled(XR_KHR_COMPOSITION_LAYER_CYLINDER_EXTENSION_NAME);
  const bool alphaBlend = m_alphaBlendSupported && placement.passthrough;
  if (alphaBlend != m_loggedAlphaBlend)
  {
    CLog::Log(LOGINFO, "OpenXR: environment blend mode {}, dimming {:.0f}%",
              alphaBlend ? "alpha blend" : "opaque", placement.dimming * 100.0f);
    m_loggedAlphaBlend = alphaBlend;
  }

  const XrResult result = m_session->RunFrame(
      alphaBlend ? XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND : XR_ENVIRONMENT_BLEND_MODE_OPAQUE,
      [&](const XrFrameState& frameState, std::vector<const XrCompositionLayerBaseHeader*>& layers)
      {
        m_lastDisplayTime = frameState.predictedDisplayTime;
        UpdateEyeSeparation(frameState.predictedDisplayTime);
        UpdateSpaceInfo(frameState.predictedDisplayTime);

        for (int i = 0; i < XR_LAYER_COUNT; ++i)
        {
          Layer& layer = m_layers[i];
          if (!layer.visible)
            continue;

          if (static_cast<XrLayerKind>(i) == XrLayerKind::BACKGROUND)
          {
            AddBackgroundLayer(layer, layers);
            continue;
          }

          const EyeQuads choice = ChooseEyeQuads(
              layer.perEye,
              {layer.eyes[0].hasImage && layer.eyes[0].swapchain,
               layer.eyes[1].hasImage && layer.eyes[1].swapchain},
              static_cast<XrLayerKind>(i) == XrLayerKind::GUI && placement.depthComfort > 0.0f);
          for (int q = 0; q < choice.count; ++q)
          {
            const EyeImages& eye = layer.eyes[choice.quads[q].image];
            const auto kind = static_cast<XrLayerKind>(i);
            XrOverlayPlacement placed;
            std::optional<GuiCylinder> cylinder;
            if (m_placers[i])
            {
              const XrRect2Di rect = ComputeOverlayImageRect(m_overlaySizes[i](), eye.height,
                                                             ImageOriginIsBottomLeft());
              placed = m_placers[i]({placement, rect});
              placed.imageRect = rect;
            }
            else
            {
              placed.quad = ComputeLayerQuad(kind, placement.screenDistance, placement.screenWidth,
                                             placement.layerOffsets, eye.width, eye.height);
              placed.imageRect = XrRect2Di{{0, 0}, {eye.width, eye.height}};
              if (cylinderSupported)
                cylinder = ComputeLayerCylinder(kind, placement.screenDistance,
                                                placement.screenWidth, placement.layerOffsets,
                                                eye.width, eye.height, placement.curvature);
              if (kind == XrLayerKind::VIDEO)
              {
                if (const auto crop = ComputeVideoCrop(layer.picture, eye.width, eye.height,
                                                       ImageOriginIsBottomLeft()))
                {
                  placed.imageRect = crop->imageRect;
                  placed.quad = ApplyVideoCrop(placed.quad, *crop);
                  if (cylinder)
                    cylinder = ApplyVideoCrop(*cylinder, *crop);
                }
              }
              if (placement.screenPitch != 0.0f)
              {
                placed.quad.pose = PitchAboutOrigin(placed.quad.pose, placement.screenPitch);
                if (cylinder)
                  cylinder->pose = PitchAboutOrigin(cylinder->pose, placement.screenPitch);
              }
            }
            XrSpace space = m_space;
            if (placed.space != XrOverlaySpace::LOCAL)
            {
              const XrPose pose = placed.space == XrOverlaySpace::LEFT_CONTROLLER
                                      ? XrPose::LEFT_GRIP
                                      : XrPose::RIGHT_GRIP;
              space = m_input ? m_input->GetPoseSpace(pose) : XR_NULL_HANDLE;
              if (!IsTracked(space, frameState.predictedDisplayTime))
                continue;
              const float opacity =
                  ComputeOpacityInHead(space, placed.quad.pose, frameState.predictedDisplayTime,
                                       placement.visibilityTurn);
              m_overlayOpacity[i].value = opacity;
              if (opacity <= 0.0f)
                continue;
            }

            // The GUI blend state writes premultiplied alpha.
            const XrCompositionLayerFlags flags =
                kind != XrLayerKind::VIDEO ? XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT : 0;
            if (cylinder)
            {
              XrCompositionLayerCylinderKHR& curved = layer.cylinders[q];
              curved = XrStruct<XrCompositionLayerCylinderKHR>(
                  XR_TYPE_COMPOSITION_LAYER_CYLINDER_KHR);
              curved.layerFlags = flags;
              curved.space = space;
              curved.eyeVisibility = choice.quads[q].visibility;
              curved.subImage.swapchain = eye.swapchain->Get();
              curved.subImage.imageRect = placed.imageRect;
              curved.pose = cylinder->pose;
              curved.radius = cylinder->radius;
              curved.centralAngle = cylinder->centralAngle;
              curved.aspectRatio = cylinder->aspectRatio;
              layers.push_back(reinterpret_cast<const XrCompositionLayerBaseHeader*>(&curved));
              continue;
            }

            XrCompositionLayerQuad& out = layer.quads[q];
            out = XrStruct<XrCompositionLayerQuad>(XR_TYPE_COMPOSITION_LAYER_QUAD);
            out.layerFlags = flags;
            out.space = space;
            out.eyeVisibility = choice.quads[q].visibility;
            out.subImage.swapchain = eye.swapchain->Get();
            out.subImage.imageRect = placed.imageRect;
            out.pose = placed.quad.pose;
            out.size = placed.quad.size;
            layers.push_back(reinterpret_cast<const XrCompositionLayerBaseHeader*>(&out));
          }
        }
        m_visibleLayers = static_cast<int>(layers.size());
      });

  if (XR_SUCCEEDED(result))
    PublishFrame(m_session->GetFrameLoop().GetTiming());

  if (!m_session->IsCreated())
    ReleaseSessionChildren();
}

void CXrOutput::AddBackgroundLayer(Layer& layer,
                                   std::vector<const XrCompositionLayerBaseHeader*>& layers)
{
  const size_t index = static_cast<size_t>(XrLayerKind::BACKGROUND);
  const EyeImages& image = layer.eyes[0];
  if (!image.hasImage || !image.swapchain || !m_viewsValid)
    return;

  // Both eyes sample the same uniform image.
  const XrRect2Di rect = ComputeOverlayImageRect(
      m_overlaySizes[index] ? m_overlaySizes[index]() : XrExtent2Di{}, image.height,
      ImageOriginIsBottomLeft());
  for (size_t v = 0; v < layer.projectionViews.size(); ++v)
  {
    XrCompositionLayerProjectionView& view = layer.projectionViews[v];
    view = XrStruct<XrCompositionLayerProjectionView>(XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW);
    view.pose = m_views[v].pose;
    view.fov = m_views[v].fov;
    view.subImage.swapchain = image.swapchain->Get();
    view.subImage.imageRect = rect;
  }

  layer.projection = XrStruct<XrCompositionLayerProjection>(XR_TYPE_COMPOSITION_LAYER_PROJECTION);
  layer.projection.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
  layer.projection.space = m_space;
  layer.projection.viewCount = static_cast<uint32_t>(layer.projectionViews.size());
  layer.projection.views = layer.projectionViews.data();
  layers.push_back(reinterpret_cast<const XrCompositionLayerBaseHeader*>(&layer.projection));
}

void CXrOutput::PublishFrame(const XrFrameTiming& timing)
{
  if (!m_frameCallback || timing.predictedDisplayPeriod <= 0)
    return;

  XrFrameSample sample;
  sample.displayTime = timing.predictedDisplayTime;
  sample.period = timing.predictedDisplayPeriod;
  sample.hostTime = timing.hostTimeAtWait;

  // The picture appears a number of periods after the frame was released; the period Kodi's clock
  // already counts is not latency.
  int64_t display = 0;
  if (ConvertToHostCounter(timing.predictedDisplayTime, display))
  {
    const double ticksPerMs = static_cast<double>(CurrentHostFrequency()) / 1000.0;
    const double untilDisplayMs = static_cast<double>(display - timing.hostTimeAtWait) / ticksPerMs;
    const double periodMs = static_cast<double>(timing.predictedDisplayPeriod) / 1.0e6;
    sample.latencyMs = static_cast<float>(std::max(0.0, untilDisplayMs - periodMs));
  }

  m_frameCallback(sample);
}

} // namespace KODI::WINDOWING::OPENXR

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "XrD3D11Output.h"

#include "XrInputBindings.h"
#include "utils/StringUtils.h"
#include "utils/log.h"

#include <algorithm>
#include <cstring>

namespace KODI::WINDOWING::OPENXR
{

namespace
{
// Placeholder placement until the settings of a later phase exist.
constexpr float QUAD_DISTANCE = 2.5f;
constexpr float QUAD_WIDTH = 3.2f;
// How much nearer each layer is than the one behind it.
constexpr float QUAD_LAYER_STEP = 0.1f;
// Skin depth to fraction of the screen distance; see ComputeGuiShiftPixels.
constexpr float DEPTH_COMFORT = 0.3f;
} // namespace

bool CXrD3D11Output::Initialize(LUID& adapterLuid)
{
  if (!m_loader.Load())
  {
    CLog::Log(LOGERROR, "OpenXR: loader not found");
    return false;
  }

  m_enabledExtensions = {m_binding.RequiredExtension()};
  const std::vector<std::string> supported = m_loader.EnumerateInstanceExtensions();
  if (std::ranges::find(supported, std::string(XR_VALVE_FRAME_CONTROLLER_EXTENSION)) !=
      supported.end())
    m_enabledExtensions.emplace_back(XR_VALVE_FRAME_CONTROLLER_EXTENSION);
  CLog::Log(LOGINFO, "OpenXR: enabling {}", StringUtils::Join(m_enabledExtensions, ", "));

  std::vector<const char*> extensionNames;
  for (const std::string& name : m_enabledExtensions)
    extensionNames.push_back(name.c_str());

  XrInstanceCreateInfo createInfo{XR_TYPE_INSTANCE_CREATE_INFO};
  std::strncpy(createInfo.applicationInfo.applicationName, "Kodi",
               XR_MAX_APPLICATION_NAME_SIZE - 1);
  createInfo.applicationInfo.apiVersion = XR_API_VERSION_1_0;
  createInfo.enabledExtensionCount = static_cast<uint32_t>(extensionNames.size());
  createInfo.enabledExtensionNames = extensionNames.data();

  XrResult result = m_loader.CreateInstance(&createInfo, &m_instance);
  if (XR_FAILED(result) || !m_loader.BindInstance(m_instance))
  {
    CLog::Log(LOGERROR, "OpenXR: unable to create an instance ({})", static_cast<int>(result));
    Shutdown();
    return false;
  }

  XrSystemGetInfo systemInfo{XR_TYPE_SYSTEM_GET_INFO};
  systemInfo.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
  result = m_loader.GetSystem(m_instance, &systemInfo, &m_systemId);
  if (XR_FAILED(result))
  {
    CLog::Log(LOGERROR, "OpenXR: no headset available ({})", static_cast<int>(result));
    Shutdown();
    return false;
  }

  XrGraphicsRequirementsD3D11KHR requirements;
  result = m_binding.GetRequirements(m_loader, m_instance, m_systemId, requirements);
  if (XR_FAILED(result))
  {
    CLog::Log(LOGERROR, "OpenXR: unable to query D3D11 requirements ({})",
              static_cast<int>(result));
    Shutdown();
    return false;
  }

  adapterLuid = requirements.adapterLuid;
  return true;
}

bool CXrD3D11Output::CreateSession(ID3D11Device* device)
{
  if (m_instance == XR_NULL_HANDLE || !device)
    return false;

  m_binding.SetDevice(device);

  XrSessionCreateInfo sessionInfo{XR_TYPE_SESSION_CREATE_INFO};
  sessionInfo.next = m_binding.SessionBinding();
  sessionInfo.systemId = m_systemId;

  m_session = std::make_unique<CXrSession>(m_loader, m_instance);
  XrResult result = m_session->Create(sessionInfo);
  if (XR_FAILED(result))
  {
    CLog::Log(LOGERROR, "OpenXR: unable to create a session ({})", static_cast<int>(result));
    m_session.reset();
    return false;
  }

  XrReferenceSpaceCreateInfo spaceInfo{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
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

  m_input = std::make_unique<CXrInput>(m_loader, m_instance, m_session->Get());
  m_input->Initialize(m_enabledExtensions);
  m_session->SetEventObserver(
      [this](const XrEventDataBuffer& event)
      {
        if (event.type == XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED && m_input)
          m_input->LogBindings();
      });

  CLog::Log(LOGINFO, "OpenXR: session created");
  return true;
}

void CXrD3D11Output::DestroySession()
{
  if (!m_session)
    return;

  m_input.reset();
  for (auto& layer : m_layers)
    layer = Layer{};
  if (m_space != XR_NULL_HANDLE)
    m_loader.DestroySpace(m_space);
  m_space = XR_NULL_HANDLE;
  m_session.reset();
}

void CXrD3D11Output::Shutdown()
{
  DestroySession();
  if (m_instance != XR_NULL_HANDLE)
    m_loader.DestroyInstance(m_instance);
  m_instance = XR_NULL_HANDLE;
  m_loader.Unload();
}

void CXrD3D11Output::ReleaseSessionChildren()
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
}

void CXrD3D11Output::ProcessEvents()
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
      m_inputCallback(m_input->ReadState());
    m_inputDelivered = true;
  }
  else if (m_inputDelivered)
  {
    if (m_inputCallback)
      m_inputCallback({});
    m_inputDelivered = false;
  }
}

void CXrD3D11Output::KeepAlive()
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

bool CXrD3D11Output::CreateSwapchain(XrLayerKind kind, int eye, int width, int height)
{
  uint32_t count = 0;
  XrResult result = m_loader.EnumerateSwapchainFormats(m_session->Get(), 0, &count, nullptr);
  if (XR_FAILED(result) || count == 0)
    return false;

  std::vector<int64_t> formats(count);
  result = m_loader.EnumerateSwapchainFormats(m_session->Get(), count, &count, formats.data());
  if (XR_FAILED(result))
    return false;

  const int64_t format = m_binding.ChooseSwapchainFormat(formats);
  if (format == 0)
  {
    CLog::Log(LOGERROR, "OpenXR: the runtime offers no usable swapchain format");
    return false;
  }

  XrSwapchainCreateInfo info{XR_TYPE_SWAPCHAIN_CREATE_INFO};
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

  std::vector<ID3D11Texture2D*> images;
  if (XR_FAILED(m_binding.EnumerateImages(m_loader, swapchain->Get(), images)) || images.empty())
    return false;

  EyeImages& target = m_layers[static_cast<size_t>(kind)].eyes[eye];
  target.swapchain = std::move(swapchain);
  target.images = std::move(images);
  target.viewFormat = GetD3D11RenderViewFormat(static_cast<DXGI_FORMAT>(format));
  target.width = width;
  target.height = height;
  target.hasImage = false;
  CLog::Log(LOGINFO, "OpenXR: layer {} eye {} swapchain {}x{}, format {}, {} images",
            static_cast<int>(kind), eye, width, height, format, target.images.size());
  return true;
}

bool CXrD3D11Output::AcquireImage(XrLayerKind kind,
                                  int eye,
                                  int width,
                                  int height,
                                  ID3D11Texture2D*& texture,
                                  DXGI_FORMAT& viewFormat)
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

  texture = target.images[index];
  viewFormat = target.viewFormat;
  return true;
}

void CXrD3D11Output::ReleaseImage(XrLayerKind kind, int eye)
{
  EyeImages& target = m_layers[static_cast<size_t>(kind)].eyes[eye];
  if (target.swapchain && target.swapchain->IsAcquired() && XR_SUCCEEDED(target.swapchain->Release()))
    target.hasImage = true;
}

void CXrD3D11Output::SetLayerVisible(XrLayerKind kind, bool visible, bool perEye)
{
  Layer& layer = m_layers[static_cast<size_t>(kind)];
  layer.visible = visible;
  layer.perEye = perEye;
}

float CXrD3D11Output::GetGuiShiftPixels(float depth, int guiWidth) const
{
  return ComputeGuiShiftPixels(depth, {m_halfIpd, QUAD_WIDTH, guiWidth, DEPTH_COMFORT});
}

void CXrD3D11Output::UpdateEyeSeparation(XrTime displayTime)
{
  XrViewLocateInfo info{XR_TYPE_VIEW_LOCATE_INFO};
  info.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
  info.displayTime = displayTime;
  info.space = m_space;

  XrViewState state{XR_TYPE_VIEW_STATE};
  std::array<XrView, 2> views{{{XR_TYPE_VIEW}, {XR_TYPE_VIEW}}};
  uint32_t count = 0;
  if (XR_FAILED(m_loader.LocateViews(m_session->Get(), &info, &state, 2, &count, views.data())) ||
      count != 2 || !(state.viewStateFlags & XR_VIEW_STATE_POSITION_VALID_BIT))
    return;

  const float halfIpd = ComputeHalfIpd(views);
  if (halfIpd > 0.0f)
    m_halfIpd = halfIpd;
}

void CXrD3D11Output::SubmitFrame()
{
  if (!m_session)
    return;

  if (!m_loggedFirstFrame && m_layers[static_cast<size_t>(XrLayerKind::GUI)].eyes[0].hasImage)
  {
    CLog::Log(LOGINFO, "OpenXR: submitting the first frame");
    m_loggedFirstFrame = true;
  }

  m_session->RunFrame(
      XR_ENVIRONMENT_BLEND_MODE_OPAQUE,
      [&](const XrFrameState& frameState, std::vector<const XrCompositionLayerBaseHeader*>& layers)
      {
        UpdateEyeSeparation(frameState.predictedDisplayTime);

        for (int i = 0; i < XR_LAYER_COUNT; ++i)
        {
          Layer& layer = m_layers[i];
          if (!layer.visible)
            continue;

          const EyeQuads choice = ChooseEyeQuads(
              layer.perEye, {layer.eyes[0].hasImage && layer.eyes[0].swapchain,
                             layer.eyes[1].hasImage && layer.eyes[1].swapchain});
          for (int q = 0; q < choice.count; ++q)
          {
            const EyeImages& eye = layer.eyes[choice.quads[q].image];
            const GuiQuad quad = ComputeLayerQuad(static_cast<XrLayerKind>(i), QUAD_DISTANCE,
                                                  QUAD_WIDTH, QUAD_LAYER_STEP, eye.width,
                                                  eye.height);
            XrCompositionLayerQuad& out = layer.quads[q];
            out = {XR_TYPE_COMPOSITION_LAYER_QUAD};
            // The GUI blend state writes premultiplied alpha.
            if (static_cast<XrLayerKind>(i) != XrLayerKind::VIDEO)
              out.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
            out.space = m_space;
            out.eyeVisibility = choice.quads[q].visibility;
            out.subImage.swapchain = eye.swapchain->Get();
            out.subImage.imageRect.extent = {eye.width, eye.height};
            out.pose = quad.pose;
            out.size = quad.size;
            layers.push_back(reinterpret_cast<const XrCompositionLayerBaseHeader*>(&out));
          }
        }
      });

  if (!m_session->IsCreated())
    ReleaseSessionChildren();
}

} // namespace KODI::WINDOWING::OPENXR

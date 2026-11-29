/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrDiagnostics.h"

#include "utils/StringUtils.h"
#include "utils/log.h"
#include "windowing/openxr/core/XrApiLoader.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace KODI::WINDOWING::OPENXR
{
namespace
{
constexpr XrViewConfigurationType kViewConfig = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;

template<typename Pfn>
Pfn GetFn(const CXrApiLoader& loader, XrInstance instance, const char* name)
{
  return reinterpret_cast<Pfn>(loader.GetProcAddress(instance, name));
}

const char* BlendModeName(XrEnvironmentBlendMode mode)
{
  switch (mode)
  {
    case XR_ENVIRONMENT_BLEND_MODE_OPAQUE:
      return "opaque";
    case XR_ENVIRONMENT_BLEND_MODE_ADDITIVE:
      return "additive";
    case XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND:
      return "alpha-blend";
    default:
      return "unknown";
  }
}

void LogExtensions(const CXrApiLoader& loader)
{
  const auto enumerate = GetFn<PFN_xrEnumerateInstanceExtensionProperties>(
      loader, XR_NULL_HANDLE, "xrEnumerateInstanceExtensionProperties");
  if (!enumerate)
    return;

  uint32_t count{0};
  if (XR_FAILED(enumerate(nullptr, 0, &count, nullptr)))
    return;
  std::vector<XrExtensionProperties> props(count, XrStruct<XrExtensionProperties>(XR_TYPE_EXTENSION_PROPERTIES));
  if (XR_FAILED(enumerate(nullptr, count, &count, props.data())))
    return;

  std::vector<std::string> names;
  for (const auto& prop : props)
    names.emplace_back(prop.extensionName);
  CLog::Log(LOGINFO, "OpenXR: {} extensions: {}", names.size(), StringUtils::Join(names, ", "));
}

void LogApiLayers(const CXrApiLoader& loader)
{
  const auto enumerate = GetFn<PFN_xrEnumerateApiLayerProperties>(loader, XR_NULL_HANDLE,
                                                                 "xrEnumerateApiLayerProperties");
  if (!enumerate)
    return;

  uint32_t count{0};
  if (XR_FAILED(enumerate(0, &count, nullptr)) || count == 0)
    return;
  std::vector<XrApiLayerProperties> props(count, XrStruct<XrApiLayerProperties>(XR_TYPE_API_LAYER_PROPERTIES));
  if (XR_FAILED(enumerate(count, &count, props.data())))
    return;

  std::vector<std::string> names;
  for (const auto& prop : props)
    names.emplace_back(prop.layerName);
  CLog::Log(LOGINFO, "OpenXR: API layers: {}", StringUtils::Join(names, ", "));
}

void LogViews(const CXrApiLoader& loader, XrInstance instance, XrSystemId systemId)
{
  const auto enumerate = GetFn<PFN_xrEnumerateViewConfigurationViews>(
      loader, instance, "xrEnumerateViewConfigurationViews");
  if (!enumerate)
    return;

  uint32_t count{0};
  if (XR_FAILED(enumerate(instance, systemId, kViewConfig, 0, &count, nullptr)))
    return;
  std::vector<XrViewConfigurationView> views(count, XrStruct<XrViewConfigurationView>(XR_TYPE_VIEW_CONFIGURATION_VIEW));
  if (XR_FAILED(enumerate(instance, systemId, kViewConfig, count, &count, views.data())))
    return;

  for (uint32_t i = 0; i < count; ++i)
  {
    CLog::Log(LOGINFO, "OpenXR: stereo view {}: recommended {}x{} (max {}x{}), samples {}", i,
              views[i].recommendedImageRectWidth, views[i].recommendedImageRectHeight,
              views[i].maxImageRectWidth, views[i].maxImageRectHeight,
              views[i].recommendedSwapchainSampleCount);
  }
}

void LogBlendModes(const CXrApiLoader& loader, XrInstance instance, XrSystemId systemId)
{
  const auto enumerate = GetFn<PFN_xrEnumerateEnvironmentBlendModes>(
      loader, instance, "xrEnumerateEnvironmentBlendModes");
  if (!enumerate)
    return;

  uint32_t count{0};
  if (XR_FAILED(enumerate(instance, systemId, kViewConfig, 0, &count, nullptr)))
    return;
  std::vector<XrEnvironmentBlendMode> modes(count);
  if (XR_FAILED(enumerate(instance, systemId, kViewConfig, count, &count, modes.data())))
    return;

  std::vector<std::string> names;
  for (const auto mode : modes)
    names.emplace_back(BlendModeName(mode));
  CLog::Log(LOGINFO, "OpenXR: blend modes: {}", StringUtils::Join(names, ", "));
}

void LogSystem(const CXrApiLoader& loader, XrInstance instance)
{
  const auto getSystem = GetFn<PFN_xrGetSystem>(loader, instance, "xrGetSystem");
  const auto getProps = GetFn<PFN_xrGetSystemProperties>(loader, instance, "xrGetSystemProperties");
  if (!getSystem || !getProps)
    return;

  XrSystemGetInfo getInfo = XrStruct<XrSystemGetInfo>(XR_TYPE_SYSTEM_GET_INFO);
  getInfo.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
  XrSystemId systemId{XR_NULL_SYSTEM_ID};
  if (const XrResult result = getSystem(instance, &getInfo, &systemId); XR_FAILED(result))
  {
    CLog::Log(LOGINFO, "OpenXR: no head mounted display system (xrGetSystem result {})",
              static_cast<int>(result));
    return;
  }

  XrSystemProperties props = XrStruct<XrSystemProperties>(XR_TYPE_SYSTEM_PROPERTIES);
  if (XR_SUCCEEDED(getProps(instance, systemId, &props)))
  {
    CLog::Log(LOGINFO,
              "OpenXR: system \"{}\" vendor {:#x}, max swapchain {}x{}, max layers {}, "
              "orientation tracking {}, position tracking {}",
              props.systemName, props.vendorId, props.graphicsProperties.maxSwapchainImageWidth,
              props.graphicsProperties.maxSwapchainImageHeight,
              props.graphicsProperties.maxLayerCount,
              props.trackingProperties.orientationTracking ? "yes" : "no",
              props.trackingProperties.positionTracking ? "yes" : "no");
  }

  LogViews(loader, instance, systemId);
  LogBlendModes(loader, instance, systemId);
}
} // namespace

XrRuntimeInfo QueryRuntimeInfo(CXrApiLoader& loader, XrInstance instance, XrSystemId systemId)
{
  XrRuntimeInfo info;

  XrInstanceProperties properties = XrStruct<XrInstanceProperties>(XR_TYPE_INSTANCE_PROPERTIES);
  if (XR_SUCCEEDED(loader.GetInstanceProperties(instance, &properties)))
  {
    info.runtime = StringUtils::Format("{} {}.{}.{}", properties.runtimeName,
                                       XR_VERSION_MAJOR(properties.runtimeVersion),
                                       XR_VERSION_MINOR(properties.runtimeVersion),
                                       XR_VERSION_PATCH(properties.runtimeVersion));
  }

  const auto getProps = GetFn<PFN_xrGetSystemProperties>(loader, instance, "xrGetSystemProperties");
  XrSystemProperties system = XrStruct<XrSystemProperties>(XR_TYPE_SYSTEM_PROPERTIES);
  if (getProps && XR_SUCCEEDED(getProps(instance, systemId, &system)))
    info.system = system.systemName;

  const auto enumerate = GetFn<PFN_xrEnumerateViewConfigurationViews>(
      loader, instance, "xrEnumerateViewConfigurationViews");
  uint32_t count{0};
  if (enumerate && XR_SUCCEEDED(enumerate(instance, systemId, kViewConfig, 0, &count, nullptr)) &&
      count > 0)
  {
    std::vector<XrViewConfigurationView> views(
        count, XrStruct<XrViewConfigurationView>(XR_TYPE_VIEW_CONFIGURATION_VIEW));
    if (XR_SUCCEEDED(enumerate(instance, systemId, kViewConfig, count, &count, views.data())))
    {
      info.viewWidth = static_cast<int>(views[0].recommendedImageRectWidth);
      info.viewHeight = static_cast<int>(views[0].recommendedImageRectHeight);
    }
  }

  return info;
}

bool SupportsAlphaBlend(const CXrApiLoader& loader, XrInstance instance, XrSystemId systemId)
{
  const auto enumerate = GetFn<PFN_xrEnumerateEnvironmentBlendModes>(
      loader, instance, "xrEnumerateEnvironmentBlendModes");
  uint32_t count{0};
  if (!enumerate || XR_FAILED(enumerate(instance, systemId, kViewConfig, 0, &count, nullptr)))
    return false;

  std::vector<XrEnvironmentBlendMode> modes(count);
  if (XR_FAILED(enumerate(instance, systemId, kViewConfig, count, &count, modes.data())))
    return false;

  return std::find(modes.begin(), modes.end(), XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND) !=
         modes.end();
}

void LogOpenXRStatus()
{
  CLog::Log(LOGINFO, "OpenXR: support built in, headers {}.{}.{}",
            XR_VERSION_MAJOR(XR_CURRENT_API_VERSION), XR_VERSION_MINOR(XR_CURRENT_API_VERSION),
            XR_VERSION_PATCH(XR_CURRENT_API_VERSION));

  CXrApiLoader loader;
  if (!loader.Load())
  {
    CLog::Log(LOGINFO, "OpenXR: loader not found");
    return;
  }

  LogApiLayers(loader);
  LogExtensions(loader);

  XrInstanceCreateInfo createInfo = XrStruct<XrInstanceCreateInfo>(XR_TYPE_INSTANCE_CREATE_INFO);
  std::strncpy(createInfo.applicationInfo.applicationName, "Kodi",
               XR_MAX_APPLICATION_NAME_SIZE - 1);
  createInfo.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 0);

  XrInstance instance{XR_NULL_HANDLE};
  const XrResult result = loader.CreateInstance(&createInfo, &instance);
  if (XR_FAILED(result))
  {
    CLog::Log(LOGINFO, "OpenXR: loader found, no usable runtime (xrCreateInstance result {})",
              static_cast<int>(result));
    return;
  }

  XrInstanceProperties properties = XrStruct<XrInstanceProperties>(XR_TYPE_INSTANCE_PROPERTIES);
  if (loader.BindInstance(instance) &&
      XR_SUCCEEDED(loader.GetInstanceProperties(instance, &properties)))
  {
    CLog::Log(LOGINFO, "OpenXR: runtime {} {}.{}.{}", properties.runtimeName,
              XR_VERSION_MAJOR(properties.runtimeVersion),
              XR_VERSION_MINOR(properties.runtimeVersion),
              XR_VERSION_PATCH(properties.runtimeVersion));
  }
  else
  {
    CLog::Log(LOGINFO, "OpenXR: runtime present, properties unavailable");
  }

  LogSystem(loader, instance);
  loader.DestroyInstance(instance);
}

} // namespace KODI::WINDOWING::OPENXR

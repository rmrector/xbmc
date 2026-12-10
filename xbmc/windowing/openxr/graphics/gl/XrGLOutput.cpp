/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/graphics/gl/XrGLOutput.h"

#include "utils/TimeUtils.h"
#include "utils/log.h"

#include <ctime>

namespace KODI::WINDOWING::OPENXR
{

XrResult CXrGLOutput::QueryGraphicsRequirements()
{
  XrVersion minVersion = 0;
  XrVersion maxVersion = 0;
  const XrResult result =
      m_binding.GetRequirements(m_loader, m_instance, GetSystemId(), minVersion, maxVersion);
  if (XR_SUCCEEDED(result))
    CLog::Log(LOGINFO, "OpenXR: runtime supports OpenGL {}.{} to {}.{}",
              XR_VERSION_MAJOR(minVersion), XR_VERSION_MINOR(minVersion),
              XR_VERSION_MAJOR(maxVersion), XR_VERSION_MINOR(maxVersion));
  return result;
}

namespace
{
// The macro exists only where openxr_platform.h was included with XR_USE_PLATFORM_EGL.
constexpr const char* EGL_EXTENSION = "XR_MNDX_egl_enable";
} // namespace

bool CXrGLOutput::IsEglExtensionEnabled() const
{
  return IsExtensionEnabled(EGL_EXTENSION);
}

std::vector<std::string> CXrGLOutput::OptionalExtensions() const
{
  std::vector<std::string> extensions;
#if defined(XR_USE_TIMESPEC)
  extensions.emplace_back(XR_KHR_CONVERT_TIMESPEC_TIME_EXTENSION_NAME);
#endif
  if (m_useEgl)
    extensions.emplace_back(EGL_EXTENSION);
  return extensions;
}

void CXrGLOutput::OnInstanceCreated()
{
#if defined(XR_USE_TIMESPEC)
  m_convertTime = nullptr;
  if (IsExtensionEnabled(XR_KHR_CONVERT_TIMESPEC_TIME_EXTENSION_NAME))
    m_convertTime = reinterpret_cast<PFN_xrConvertTimeToTimespecTimeKHR>(
        m_loader.GetProcAddress(m_instance, "xrConvertTimeToTimespecTimeKHR"));
#endif
}

bool CXrGLOutput::ConvertToHostCounter(XrTime time, int64_t& counter) const
{
#if defined(XR_USE_TIMESPEC)
  // The extension's clock is CLOCK_MONOTONIC. CurrentHostCounter() counts nanoseconds of
  // CLOCK_MONOTONIC_RAW on Linux, which has drifted from it by seconds since boot, so the two
  // clocks are compared now.
  timespec display{};
  if (!m_convertTime || XR_FAILED(m_convertTime(m_instance, time, &display)))
    return false;

  timespec monotonic{};
  clock_gettime(CLOCK_MONOTONIC, &monotonic);
  const int64_t hostNow = CurrentHostCounter();

  const int64_t displayNs = static_cast<int64_t>(display.tv_sec) * 1000000000LL + display.tv_nsec;
  const int64_t monotonicNs =
      static_cast<int64_t>(monotonic.tv_sec) * 1000000000LL + monotonic.tv_nsec;
  counter = displayNs - (monotonicNs - hostNow);
  return true;
#else
  return false;
#endif
}

bool CXrGLOutput::Recover()
{
  if (IsSessionCreated())
    return true;

  if (IsInstanceLossPending())
  {
    Shutdown();
    if (!Initialize())
      return false;
  }

  return CreateSession();
}

bool CXrGLOutput::AcquireFramebuffer(
    XrLayerKind kind, int eye, int width, int height, unsigned int& framebuffer)
{
  XrImageHandle image = 0;
  int64_t format = 0;
  if (!AcquireImage(kind, eye, width, height, image, format))
    return false;

  framebuffer = m_targets.Bind(static_cast<unsigned int>(image), width, height);
  if (framebuffer == 0)
  {
    ReleaseImage(kind, eye);
    return false;
  }
  return true;
}

} // namespace KODI::WINDOWING::OPENXR

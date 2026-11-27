/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/core/IXrApi.h"
#include "windowing/openxr/core/XrAndroid.h"
#include "windowing/openxr/graphics/XrGraphicsBinding.h"

// The GLES part of openxr_platform.h names EGLenum. Without EGL headers (Windows) only the
// typedef is needed for it to parse; nothing here calls EGL.
#if __has_include(<EGL/egl.h>)
#include <EGL/egl.h>
#else
using EGLenum = unsigned int;
#endif

#define XR_USE_GRAPHICS_API_OPENGL
#define XR_USE_GRAPHICS_API_OPENGL_ES
#if defined(TARGET_POSIX)
#define XR_USE_TIMESPEC
#endif
#include <openxr/openxr_platform.h>

namespace KODI::WINDOWING::OPENXR
{

//! GL internal formats, written out so that choosing a format needs no GL headers.
constexpr int64_t XR_GL_RGBA8 = 0x8058;
constexpr int64_t XR_GL_SRGB8_ALPHA8 = 0x8C43;

/*!
 * \brief OpenGL or OpenGL ES graphics of an OpenXR session.
 *
 * The platform specific session binding (GLX, EGL, ...) is created by the window system that owns
 * the context and handed over with SetSessionBinding().
 */
class CXrGraphicsBindingGL : public IXrGraphicsBinding
{
public:
  enum class Api
  {
    GL,
    GLES,
  };

  explicit CXrGraphicsBindingGL(Api api) : m_api(api) {}

  const char* RequiredExtension() const override;
  const XrBaseInStructure* SessionBinding() const override { return m_sessionBinding; }
  /*!
   * \brief Prefers SRGB8_ALPHA8, then RGBA8. Only formats with alpha are usable: the GUI and
   *        subtitle layers are blended by the compositor.
   */
  int64_t ChooseSwapchainFormat(const std::vector<int64_t>& supported) const override;

  /*!
   * \brief Queries the GL or GLES versions the runtime supports.
   *
   * Must be called before the session is created.
   */
  XrResult GetRequirements(const IXrApi& api,
                           XrInstance instance,
                           XrSystemId systemId,
                           XrVersion& minVersion,
                           XrVersion& maxVersion) const;

  //! The structure must outlive the session creation call.
  void SetSessionBinding(const XrBaseInStructure* binding) { m_sessionBinding = binding; }

  //! The handles are GL texture names.
  XrResult EnumerateImages(IXrApi& api,
                           XrSwapchain swapchain,
                           std::vector<XrImageHandle>& images) const override;

private:
  Api m_api;
  const XrBaseInStructure* m_sessionBinding{nullptr};
};

} // namespace KODI::WINDOWING::OPENXR

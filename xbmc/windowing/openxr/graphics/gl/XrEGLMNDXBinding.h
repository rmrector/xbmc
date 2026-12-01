/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

// Must come before anything that includes openxr_platform.h: it declares the EGL binding only
// when this is set.
#define XR_USE_PLATFORM_EGL

#include "windowing/openxr/graphics/gl/XrGraphicsBindingGL.h"

#include <EGL/egl.h>

namespace KODI::WINDOWING::OPENXR
{

//! The XR_MNDX_egl_enable entry of the session create info, describing the window system's EGL
//! context.
class CXrEGLMNDXSessionBinding
{
public:
  //! The context must be current on the thread that creates the session.
  bool Create(EGLDisplay display, EGLConfig config, EGLContext context);

  //! Valid after Create() succeeded, for as long as this object lives.
  const XrBaseInStructure* Get() const
  {
    return reinterpret_cast<const XrBaseInStructure*>(&m_binding);
  }

private:
  XrGraphicsBindingEGLMNDX m_binding = XrStruct<XrGraphicsBindingEGLMNDX>(XR_TYPE_GRAPHICS_BINDING_EGL_MNDX);
};

} // namespace KODI::WINDOWING::OPENXR

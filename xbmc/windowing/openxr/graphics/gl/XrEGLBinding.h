/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/graphics/gl/XrGraphicsBindingGL.h"

#include <EGL/egl.h>

namespace KODI::WINDOWING::OPENXR
{

//! The OpenGL ES entry of the session create info on Android, describing the window system's EGL
//! context.
class CXrEGLSessionBinding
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
  XrGraphicsBindingOpenGLESAndroidKHR m_binding =
      XrStruct<XrGraphicsBindingOpenGLESAndroidKHR>(XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR);
};

} // namespace KODI::WINDOWING::OPENXR

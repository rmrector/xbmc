/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

// Must come before anything that includes openxr_platform.h: it declares the Xlib binding only
// when this is set.
#define XR_USE_PLATFORM_XLIB
// The X11 backend also needs the EGL binding, and the header is read only once.
#define XR_USE_PLATFORM_EGL
// openxr_platform.h uses these types without including their headers. glx.h pulls in the GL
// headers, which must see GL_GLEXT_PROTOTYPES first (system_gl.h defines it).
#include "system_gl.h"

#include <GL/glx.h>
#include <X11/Xlib.h>

#include "windowing/openxr/graphics/gl/XrGraphicsBindingGL.h"

namespace KODI::WINDOWING::OPENXR
{

//! The Xlib/GLX entry of the session create info, describing the window system's GL context.
class CXrGLXSessionBinding
{
public:
  /*!
   * \brief Describes a GLX context that is current on \p window.
   * \return False when the window's visual has no matching framebuffer configuration.
   */
  bool Create(Display* display, int screen, Window window, GLXContext context);

  //! Valid after Create() succeeded, for as long as this object lives.
  const XrBaseInStructure* Get() const
  {
    return reinterpret_cast<const XrBaseInStructure*>(&m_binding);
  }

private:
  XrGraphicsBindingOpenGLXlibKHR m_binding = XrStruct<XrGraphicsBindingOpenGLXlibKHR>(XR_TYPE_GRAPHICS_BINDING_OPENGL_XLIB_KHR);
};

} // namespace KODI::WINDOWING::OPENXR

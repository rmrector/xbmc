/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/graphics/gl/XrGLXBinding.h"

#include "utils/log.h"

namespace KODI::WINDOWING::OPENXR
{

bool CXrGLXSessionBinding::Create(Display* display, int screen, Window window, GLXContext context)
{
  XWindowAttributes attributes;
  if (!display || !context || !XGetWindowAttributes(display, window, &attributes))
    return false;

  // Kodi creates its context from the window's visual, so the framebuffer configuration is the
  // one that belongs to that visual.
  const VisualID visualId = XVisualIDFromVisual(attributes.visual);
  int count = 0;
  GLXFBConfig* configs = glXGetFBConfigs(display, screen, &count);
  GLXFBConfig match = nullptr;
  for (int i = 0; configs && i < count && !match; ++i)
  {
    int id = 0;
    if (glXGetFBConfigAttrib(display, configs[i], GLX_VISUAL_ID, &id) == Success &&
        static_cast<VisualID>(id) == visualId)
      match = configs[i];
  }
  if (configs)
    XFree(configs);

  if (!match)
  {
    CLog::Log(LOGERROR, "OpenXR: no GLX framebuffer configuration for visual 0x{:x}", visualId);
    return false;
  }

  m_binding = XrStruct<XrGraphicsBindingOpenGLXlibKHR>(XR_TYPE_GRAPHICS_BINDING_OPENGL_XLIB_KHR);
  m_binding.xDisplay = display;
  m_binding.visualid = static_cast<uint32_t>(visualId);
  m_binding.glxFBConfig = match;
  m_binding.glxDrawable = window;
  m_binding.glxContext = context;
  return true;
}

} // namespace KODI::WINDOWING::OPENXR

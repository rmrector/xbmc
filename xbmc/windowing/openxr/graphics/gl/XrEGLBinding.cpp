/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/graphics/gl/XrEGLBinding.h"

namespace KODI::WINDOWING::OPENXR
{

bool CXrEGLSessionBinding::Create(EGLDisplay display, EGLConfig config, EGLContext context)
{
  if (display == EGL_NO_DISPLAY || !config || context == EGL_NO_CONTEXT)
    return false;

  m_binding = XrStruct<XrGraphicsBindingOpenGLESAndroidKHR>(
      XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR);
  m_binding.display = display;
  m_binding.config = config;
  m_binding.context = context;
  return true;
}

} // namespace KODI::WINDOWING::OPENXR

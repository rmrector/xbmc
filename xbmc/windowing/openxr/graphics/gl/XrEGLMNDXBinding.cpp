/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/graphics/gl/XrEGLMNDXBinding.h"

namespace KODI::WINDOWING::OPENXR
{

bool CXrEGLMNDXSessionBinding::Create(EGLDisplay display, EGLConfig config, EGLContext context)
{
  if (display == EGL_NO_DISPLAY || !config || context == EGL_NO_CONTEXT)
    return false;

  m_binding = XrStruct<XrGraphicsBindingEGLMNDX>(XR_TYPE_GRAPHICS_BINDING_EGL_MNDX);
  m_binding.getProcAddress = reinterpret_cast<PFN_xrEglGetProcAddressMNDX>(&eglGetProcAddress);
  m_binding.display = display;
  m_binding.config = config;
  m_binding.context = context;
  return true;
}

} // namespace KODI::WINDOWING::OPENXR

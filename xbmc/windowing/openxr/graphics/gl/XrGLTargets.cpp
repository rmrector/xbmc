/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/graphics/gl/XrGLTargets.h"

#include "utils/log.h"

#include "system_gl.h"

#include <cstring>

namespace KODI::WINDOWING::OPENXR
{

namespace
{
// A few layers, two eyes and a handful of images each; more means swapchains were replaced.
constexpr size_t MAX_TARGETS = 64;
} // namespace

unsigned int CXrGLTargets::Bind(unsigned int texture, int width, int height)
{
  auto it = m_targets.find(texture);
  if (it != m_targets.end() && (it->second.width != width || it->second.height != height))
  {
    glDeleteFramebuffers(1, &it->second.framebuffer);
    m_targets.erase(it);
    it = m_targets.end();
  }

  if (it == m_targets.end())
  {
    // Textures of replaced swapchains are never reported back, so their entries age out here.
    if (m_targets.size() >= MAX_TARGETS)
      Clear();

    if (m_depthStencil == 0)
      glGenRenderbuffers(1, &m_depthStencil);
    if (m_depthWidth != width || m_depthHeight != height)
    {
      // Respecifying keeps it attached to the framebuffers that already use it.
      glBindRenderbuffer(GL_RENDERBUFFER, m_depthStencil);
      glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
      glBindRenderbuffer(GL_RENDERBUFFER, 0);
      m_depthWidth = width;
      m_depthHeight = height;
    }

    Target target{0, width, height};
    glGenFramebuffers(1, &target.framebuffer);
    it = m_targets.emplace(texture, target).first;
  }

  glBindFramebuffer(GL_FRAMEBUFFER, it->second.framebuffer);
#if defined(HAS_GLES)
  // Kodi's output is already gamma encoded and the compositor decodes the sRGB image, so
  // writes must not be encoded again (GLES does it by default for sRGB attachments).
  static const bool hasSrgbWriteControl = [] {
    const char* extensions = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    return extensions && std::strstr(extensions, "GL_EXT_sRGB_write_control") != nullptr;
  }();
  if (hasSrgbWriteControl)
    glDisable(0x8DB9 /* GL_FRAMEBUFFER_SRGB_EXT */);
#endif
  // The name is attached on every bind: the runtime may reuse one for a new texture.
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER,
                            m_depthStencil);

  const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
  if (status != GL_FRAMEBUFFER_COMPLETE)
  {
    CLog::Log(LOGERROR, "OpenXR: framebuffer of image {} ({}x{}) is not usable (status 0x{:x})",
              texture, width, height, status);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return 0;
  }

  return it->second.framebuffer;
}

void CXrGLTargets::Clear()
{
  for (const auto& [texture, target] : m_targets)
    glDeleteFramebuffers(1, &target.framebuffer);
  m_targets.clear();

  if (m_depthStencil != 0)
    glDeleteRenderbuffers(1, &m_depthStencil);
  m_depthStencil = 0;
  m_depthWidth = 0;
  m_depthHeight = 0;
}

} // namespace KODI::WINDOWING::OPENXR

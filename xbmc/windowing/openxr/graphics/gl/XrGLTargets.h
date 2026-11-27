/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <unordered_map>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Framebuffers that draw into the textures of OpenXR swapchain images.
 *
 * One framebuffer per image, and one depth/stencil renderbuffer per image size shared by all of
 * them: the depth buffer must be as large as the image but holds nothing between layers.
 * Every call needs the GL context current.
 */
class CXrGLTargets
{
public:
  CXrGLTargets() = default;
  ~CXrGLTargets() { Clear(); }
  CXrGLTargets(const CXrGLTargets&) = delete;
  CXrGLTargets& operator=(const CXrGLTargets&) = delete;

  /*!
   * \brief Binds the framebuffer of an image, creating it if needed.
   * \param texture GL name of the swapchain image.
   * \return The framebuffer, or 0 when it is not complete.
   */
  unsigned int Bind(unsigned int texture, int width, int height);

  //! Deletes everything; the next Bind() creates it again.
  void Clear();

private:
  struct Target
  {
    unsigned int framebuffer{0};
    int width{0};
    int height{0};
  };

  std::unordered_map<unsigned int, Target> m_targets;
  unsigned int m_depthStencil{0};
  int m_depthWidth{0};
  int m_depthHeight{0};
};

} // namespace KODI::WINDOWING::OPENXR

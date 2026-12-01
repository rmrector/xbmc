/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/graphics/gl/XrGLTargets.h"
#include "windowing/openxr/graphics/gl/XrGraphicsBindingGL.h"
#include "windowing/openxr/output/XrOutput.h"

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief The OpenGL part of CXrOutput: requirements, framebuffers on the image textures and time
 *        conversion.
 *
 * The window system owns the GL context. It describes it with SetSessionBinding() before
 * CreateSession(), and has it current whenever images are acquired or the targets are cleared.
 */
class CXrGLOutput : public CXrOutput
{
public:
  explicit CXrGLOutput(CXrGraphicsBindingGL::Api api) : m_binding(api) {}

  //! The structure must outlive the session.
  void SetSessionBinding(const XrBaseInStructure* binding) { m_binding.SetSessionBinding(binding); }
  bool HasSessionBinding() const { return m_binding.SessionBinding() != nullptr; }

  //! Asks for XR_MNDX_egl_enable at instance creation; the session binding is then an EGL one.
  void SetUseEgl(bool useEgl) { m_useEgl = useEgl; }
  bool IsEglExtensionEnabled() const;

  //! Creates the session again after it was lost, and the instance first if that was lost.
  bool Recover();

  /*!
   * \brief Acquires the image of a layer's eye and binds a framebuffer drawing into it.
   * \param framebuffer The bound framebuffer.
   */
  bool AcquireFramebuffer(XrLayerKind kind,
                          int eye,
                          int width,
                          int height,
                          unsigned int& framebuffer);

  //! Deletes the framebuffers, which are tied to the GL context.
  void ClearFramebuffers() { m_targets.Clear(); }

protected:
  IXrGraphicsBinding& GetBinding() override { return m_binding; }
  XrResult QueryGraphicsRequirements() override;
  std::vector<std::string> OptionalExtensions() const override;
  void OnInstanceCreated() override;
  bool ConvertToHostCounter(XrTime time, int64_t& counter) const override;
  bool ImageOriginIsBottomLeft() const override { return true; }

private:
  CXrGraphicsBindingGL m_binding;
  CXrGLTargets m_targets;
  bool m_useEgl{false};
#if defined(XR_USE_TIMESPEC)
  PFN_xrConvertTimeToTimespecTimeKHR m_convertTime{nullptr};
#endif
};

} // namespace KODI::WINDOWING::OPENXR

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "DRMPRIMEEGL.h"
#include "cores/VideoPlayer/VideoRenderers/LinuxRendererGL.h"

/*!
 * \brief Draws NV12 DRM PRIME buffers in desktop OpenGL by importing each plane through EGL.
 *
 * Needs an EGL display, so only the X11 window system with an EGL context can use it.
 */
class CRendererDRMPRIMEGL : public CLinuxRendererGL
{
public:
  CRendererDRMPRIMEGL() = default;
  ~CRendererDRMPRIMEGL() override;

  static CBaseRenderer* Create(CVideoBuffer* buffer);
  static void Register();

  bool Configure(const VideoPicture& picture, float fps, unsigned int orientation) override;

  void ReleaseBuffer(int idx) override;
  bool NeedBuffer(int idx) override;

protected:
  void AfterRenderHook(int idx) override;

  bool UploadTexture(int index) override;
  void DeleteTexture(int index) override;
  bool CreateTexture(int index) override;

  EShaderFormat GetShaderFormat() override { return SHADER_NV12; }

private:
  void DeleteFence(int idx);

  CDRMPRIMETexturePool m_texturePool;
  GLsync m_fences[NUM_BUFFERS]{};
};

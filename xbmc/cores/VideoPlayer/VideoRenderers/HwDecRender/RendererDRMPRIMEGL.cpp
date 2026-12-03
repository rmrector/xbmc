/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "RendererDRMPRIMEGL.h"

#include "ServiceBroker.h"
#include "cores/VideoPlayer/Buffers/VideoBufferDRMPRIME.h"
#include "cores/VideoPlayer/VideoRenderers/RenderFactory.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/log.h"
#include "windowing/X11/WinSystemX11GLContext.h"

#include <cstring>

namespace
{
EGLDisplay GetEGLDisplay()
{
  auto* winSystem = dynamic_cast<KODI::WINDOWING::X11::CWinSystemX11GLContext*>(
      CServiceBroker::GetWinSystem());
  return winSystem ? winSystem->GetEGLDisplay() : EGL_NO_DISPLAY;
}
} // namespace

CRendererDRMPRIMEGL::~CRendererDRMPRIMEGL()
{
  for (int i = 0; i < NUM_BUFFERS; ++i)
    DeleteTexture(i);

  // renderer destruction runs on the render thread with the GL context current
  m_texturePool.ReleaseAll();
}

CBaseRenderer* CRendererDRMPRIMEGL::Create(CVideoBuffer* buffer)
{
  if (!buffer)
    return nullptr;

  const auto settings = CServiceBroker::GetSettingsComponent()->GetSettings();
  if (!settings->GetBool(CSettings::SETTING_VIDEOPLAYER_USEPRIMEDECODER))
    return nullptr;

  auto* drmBuffer = dynamic_cast<CVideoBufferDRMPRIME*>(buffer);
  if (!drmBuffer || !drmBuffer->AcquireDescriptor())
    return nullptr;

  uint32_t format = 0;
  uint64_t modifier = 0;
  const AVDRMFrameDescriptor* descriptor = drmBuffer->GetDescriptor();
  if (descriptor && descriptor->nb_layers == 1)
  {
    format = descriptor->layers[0].format;
    modifier = descriptor->objects[0].format_modifier;
  }
  drmBuffer->ReleaseDescriptor();

  CLog::Log(LOGINFO, "CRendererDRMPRIMEGL::{} - buffer fourcc {:#x} modifier {:#x}", __FUNCTION__,
            format, modifier);

  if (format != DRM_FORMAT_NV12 && format != DRM_FORMAT_P010)
  {
    CLog::Log(LOGINFO, "CRendererDRMPRIMEGL::{} - only NV12 and P010 are supported", __FUNCTION__);
    return nullptr;
  }

  const EGLDisplay display = GetEGLDisplay();
  if (display == EGL_NO_DISPLAY || !CDRMPRIMETextureYUV::SupportsImport(display, format, modifier))
  {
    CLog::Log(LOGINFO, "CRendererDRMPRIMEGL::{} - the EGL display cannot import the planes",
              __FUNCTION__);
    return nullptr;
  }

  return new CRendererDRMPRIMEGL();
}

void CRendererDRMPRIMEGL::Register()
{
  VIDEOPLAYER::CRendererFactory::RegisterRenderer("drm_prime_gl", CRendererDRMPRIMEGL::Create);
}

bool CRendererDRMPRIMEGL::Configure(const VideoPicture& picture,
                                    float fps,
                                    unsigned int orientation)
{
  const EGLDisplay display = GetEGLDisplay();
  if (display == EGL_NO_DISPLAY)
    return false;

  m_texturePool.ReleaseAll();
  m_texturePool.Init(display);

  for (int i = 0; i < NUM_BUFFERS; ++i)
    DeleteFence(i);

  return CLinuxRendererGL::Configure(picture, fps, orientation);
}

bool CRendererDRMPRIMEGL::CreateTexture(int index)
{
  CPictureBuffer& buf = m_buffers[index];
  YuvImage& im = buf.image;
  CYuvPlane(&planes)[YuvImage::MAX_PLANES] = buf.fields[0];

  DeleteTexture(index);

  memset(&im, 0, sizeof(im));
  memset(&planes, 0, sizeof(CYuvPlane[YuvImage::MAX_PLANES]));
  im.height = m_sourceHeight;
  im.width = m_sourceWidth;
  im.cshift_x = 1;
  im.cshift_y = 1;

  planes[0].id = 1;

  return true;
}

void CRendererDRMPRIMEGL::DeleteTexture(int index)
{
  ReleaseBuffer(index);

  CPictureBuffer& buf = m_buffers[index];
  buf.fields[FIELD_FULL][0].id = 0;
  buf.fields[FIELD_FULL][1].id = 0;
  buf.fields[FIELD_FULL][2].id = 0;
}

bool CRendererDRMPRIMEGL::UploadTexture(int index)
{
  CPictureBuffer& buf = m_buffers[index];

  auto* drmBuffer = dynamic_cast<CVideoBufferDRMPRIME*>(buf.videoBuffer);
  if (!drmBuffer || !drmBuffer->IsValid())
  {
    CLog::Log(LOGDEBUG, "CRendererDRMPRIMEGL::{} - buffer {} is not valid", __FUNCTION__, index);
    return false;
  }

  CDRMPRIMETextureYUV* texture = m_texturePool.GetYUV(drmBuffer);
  if (!texture)
  {
    CLog::Log(LOGERROR, "CRendererDRMPRIMEGL::{} - importing buffer {} failed", __FUNCTION__,
              index);
    return false;
  }

  const YuvImage& im = buf.image;
  CYuvPlane(&planes)[3] = buf.fields[0];

  const CSizeInt size = texture->GetTextureSize();
  planes[0].texwidth = size.Width();
  planes[0].texheight = size.Height();

  planes[1].texwidth = planes[0].texwidth >> im.cshift_x;
  planes[1].texheight = planes[0].texheight >> im.cshift_y;
  planes[2].texwidth = planes[1].texwidth;
  planes[2].texheight = planes[1].texheight;

  for (auto& plane : planes)
  {
    plane.pixpertex_x = 1;
    plane.pixpertex_y = 1;
  }

  // The chroma plane serves as both U and V, as in the NV12 shader.
  planes[0].id = texture->GetTexture(0);
  planes[1].id = texture->GetTexture(1);
  planes[2].id = texture->GetTexture(1);

  CalculateTextureSourceRects(index, 3);
  return true;
}

void CRendererDRMPRIMEGL::DeleteFence(int idx)
{
  if (glIsSync(m_fences[idx]))
    glDeleteSync(m_fences[idx]);
  m_fences[idx] = {};
}

void CRendererDRMPRIMEGL::AfterRenderHook(int idx)
{
  DeleteFence(idx);
  m_fences[idx] = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
}

bool CRendererDRMPRIMEGL::NeedBuffer(int idx)
{
  if (!glIsSync(m_fences[idx]))
    return false;

  GLint state;
  GLsizei length;
  glGetSynciv(m_fences[idx], GL_SYNC_STATUS, 1, &length, &state);
  if (state != GL_SIGNALED)
    return true;

  DeleteFence(idx);
  return false;
}

void CRendererDRMPRIMEGL::ReleaseBuffer(int idx)
{
  DeleteFence(idx);
  CLinuxRendererGL::ReleaseBuffer(idx);
}

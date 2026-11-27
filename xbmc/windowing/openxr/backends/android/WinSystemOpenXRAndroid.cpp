/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/backends/android/WinSystemOpenXRAndroid.h"

#include "ServiceBroker.h"
#include "cores/VideoPlayer/VideoRenderers/DebugInfo.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/log.h"
#include "windowing/GraphicContext.h"
#include "windowing/WindowSystemFactory.h"

#include "platform/android/activity/XBMCApp.h"

#include <android/native_activity.h>

#include "system_gl.h"

namespace KODI::WINDOWING::OPENXR
{

void CWinSystemOpenXRAndroid::Register()
{
  CWindowSystemFactory::RegisterWindowSystem(CreateWinSystem, "openxr");
}

std::unique_ptr<CWinSystemBase> CWinSystemOpenXRAndroid::CreateWinSystem()
{
  return std::make_unique<CWinSystemOpenXRAndroid>();
}

bool CWinSystemOpenXRAndroid::CreateSession()
{
  const ANativeActivity* activity = CXBMCApp::Get().GetNativeActivity();
  if (!activity || !activity->vm || !activity->clazz)
  {
    CLog::Log(LOGERROR, "OpenXR: no JavaVM or activity");
    return false;
  }
  m_xr.SetAndroidContext(activity->vm, activity->clazz);

  if (!m_xr.Initialize())
    return false;

  if (!m_sessionBinding.Create(GetEGLDisplay(), GetEGLConfig(), GetEGLContext()))
  {
    CLog::Log(LOGERROR, "OpenXR: the window has no EGL context");
    return false;
  }

  m_xr.SetSessionBinding(m_sessionBinding.Get());
  return m_xr.CreateSession();
}

bool CWinSystemOpenXRAndroid::CreateNewWindow(const std::string& name,
                                          bool fullScreen,
                                          RESOLUTION_INFO& res)
{
  if (!CWinSystemAndroidGLESContext::CreateNewWindow(name, fullScreen, res))
    return false;

  // A new window keeps the context, and with it the session.
  if (m_core.IsAvailable())
    return true;

  const bool available = CreateSession();
  if (!available)
    CLog::Log(LOGWARNING, "OpenXR: unavailable, using the desktop window");
  m_core.SetAvailable(available);
  m_core.Attach(m_xr);

  // No keep-alive thread: it would submit frames from a thread the GL context is not current on.
  if (available)
    m_core.WaitForSessionRunning(m_xr);

  return true;
}

bool CWinSystemOpenXRAndroid::DestroyRenderSystem()
{
  m_core.SetGamepadActive(false);
  m_core.SetAvailable(false);
  m_framebuffer = 0;
  // The framebuffers belong to the context, which is still current here.
  m_xr.ClearFramebuffers();
  return CWinSystemAndroidGLESContext::DestroyRenderSystem();
}

bool CWinSystemOpenXRAndroid::DestroyWindowSystem()
{
  m_xr.Shutdown();
  return CWinSystemAndroidGLESContext::DestroyWindowSystem();
}

bool CWinSystemOpenXRAndroid::BeginRender()
{
  if (!CWinSystemAndroidGLESContext::BeginRender())
    return false;

  m_xrAttached = false;
  m_eye = 0;
  m_currentLayer = XrLayerKind::GUI;
  m_framebuffer = 0;
  m_acquired = {};
  m_used = {};
  if (!m_core.IsAvailable())
    return true;

  m_core.OnFrameBegin();
  if (!m_xr.IsRunning())
    return true;

  m_xrAttached = AttachLayer(XrLayerKind::GUI);
  return true;
}

bool CWinSystemOpenXRAndroid::AttachLayer(XrLayerKind kind)
{
  const auto index = static_cast<size_t>(kind);
  unsigned int& framebuffer = m_acquired[index][m_eye];
  if (framebuffer == 0)
  {
    if (!m_xr.AcquireFramebuffer(kind, m_eye, m_nWidth, m_nHeight, framebuffer))
    {
      framebuffer = 0;
      return false;
    }
  }
  else
  {
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
  }

  m_framebuffer = framebuffer;
  m_used[index][m_eye] = true;
  return true;
}

void CWinSystemOpenXRAndroid::SetStereoMode(RenderStereoMode mode, RenderStereoView view)
{
  CRenderSystemBase::SetStereoMode(mode, view);
  if (mode != RenderStereoMode::SEPARATE_EYES || view == RenderStereoView::OFF || !m_xrAttached)
    return;

  // Each eye has its own images, so the GUI pass of an eye starts on its GUI image.
  m_eye = view == RenderStereoView::RIGHT ? 1 : 0;
  m_currentLayer = XrLayerKind::GUI;
  AttachLayer(XrLayerKind::GUI);
}

float CWinSystemOpenXRAndroid::GetSeparateEyesShift(float factor)
{
  return m_xr.GetGuiShiftPixels(factor, m_nWidth);
}

int CWinSystemOpenXRAndroid::GetBufferAge()
{
  return m_xrAttached ? 0 : CWinSystemAndroidGLESContext::GetBufferAge();
}

void CWinSystemOpenXRAndroid::SetRenderLayer(RenderLayer layer, const CRect& videoRect)
{
  if (!m_xrAttached)
    return;

  XrLayerKind kind{XrLayerKind::GUI};
  switch (layer)
  {
    case RenderLayer::VIDEO:
      kind = XrLayerKind::VIDEO;
      break;
    case RenderLayer::SUBTITLES:
      kind = XrLayerKind::SUBTITLES;
      break;
    case RenderLayer::DEBUG_OVERLAY:
      kind = XrLayerKind::DEBUG_PANEL;
      break;
    case RenderLayer::GUI:
      break;
  }

  const XrLayerKind previous = m_currentLayer;
  if (!AttachLayer(kind))
    return;
  m_currentLayer = kind;

  // Back from the debug text, the GUI continues on what it already drew.
  if (kind == XrLayerKind::GUI && previous == XrLayerKind::DEBUG_PANEL)
    return;

  ResetScissors();

  // The depth buffer is shared by all images and holds what the previous layer left in it.
  // Over a video that is not full screen the GUI has already drawn the rest of the window, so
  // only its depth and the video's area are cleared.
  if (kind == XrLayerKind::GUI && !GetGfxContext().IsFullScreenVideo())
  {
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    ClearBuffers(0);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    SetScissors(videoRect);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ResetScissors();
    return;
  }

  // Only the video is opaque; what is drawn over it must leave it visible.
  ClearBuffers(kind == XrLayerKind::VIDEO ? 0xFF000000 : 0x00000000);
}

void CWinSystemOpenXRAndroid::PresentRenderImpl(bool rendered)
{
  if (!m_core.IsAvailable())
  {
    CWinSystemAndroidGLESContext::PresentRenderImpl(rendered);
    return;
  }

  const auto lock = m_core.OnPresent();

  const bool wasAttached = m_xrAttached;
  if (wasAttached)
  {
    RenderDebugPreview();
    // The runtime reads the images from its own context.
    glFlush();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    m_framebuffer = 0;
    m_xrAttached = false;
  }

  for (size_t i = 0; i < m_acquired.size(); ++i)
  {
    const auto kind = static_cast<XrLayerKind>(i);
    for (int eye = 0; eye < 2; ++eye)
    {
      if (m_acquired[i][eye] != 0)
        m_xr.ReleaseImage(kind, eye);
    }
    if (rendered && wasAttached)
      m_xr.SetLayerVisible(kind, m_used[i][0], m_used[i][1]);
  }
  m_acquired = {};

  m_xr.ProcessEvents();
  if (m_xr.CanRecover())
    TryRecover();
  m_core.SetGamepadActive(m_xr.IsRunning());
  m_core.UpdatePlacement(m_xr);
  m_core.UpdateAutoPause(m_xr);

  // The GUI is rendered once per eye while the headset shows it; the window needs one pass.
  CGraphicContext& gfx = GetGfxContext();
  if (m_xr.IsRunning())
    gfx.SetStereoMode(RenderStereoMode::SEPARATE_EYES);
  else if (gfx.GetStereoMode() == RenderStereoMode::SEPARATE_EYES)
    gfx.SetStereoMode(RenderStereoMode::OFF);

  if (m_xr.IsRunning())
    m_xr.SubmitFrame();
  else
    CWinSystemAndroidGLESContext::PresentRenderImpl(rendered);
}

void CWinSystemOpenXRAndroid::RenderDebugPreview()
{
  const auto settingsComponent = CServiceBroker::GetSettingsComponent();
  const bool enabled =
      settingsComponent && settingsComponent->GetSettings()->GetBool(
                               CSettings::SETTING_VIDEOSCREEN_XRDEBUGPREVIEW);
  if (!enabled)
  {
    if (m_debugPreviewActive)
      m_debugPreview.Dispose();
    m_debugPreviewActive = false;
    return;
  }

  // The player's own debug information is already on this layer.
  if (m_used[static_cast<size_t>(XrLayerKind::DEBUG_PANEL)][0])
    return;

  if (!m_debugPreviewActive)
  {
    m_debugPreview.Initialize();

    DEBUG_INFO_PLAYER info;
    info.audio = "Player: aud:ac3 passthrough, 48000 Hz, 5.1 channels, delay: 0.000 s";
    info.video = "Player: vid:hevc hw, 3840x2160 (8-bit) 23.976 fps, deint: none";
    info.player = "Player: a/v:+0.002 s, dropped:0 skipped:0 pc:2 cpu:3% a/v err:0";
    info.vsync = "VSyncOff: 0.1 latency: 22.200  VSync: refresh:90.000 missed:0 speed:100.000%";
    info.display = "Headset: 90.0 Hz, latency 12.3 ms, IPD 63.0 mm, FOCUSED";
    m_debugPreview.SetInfo(info);
    m_debugPreviewActive = true;
  }

  CGraphicContext& gfx = GetGfxContext();
  CRect rect(0.0f, 0.0f, static_cast<float>(gfx.GetWidth()), static_cast<float>(gfx.GetHeight()));
  m_eye = 0;
  SetRenderLayer(RenderLayer::DEBUG_OVERLAY, rect);
  m_debugPreview.Render(rect, rect, rect);
}

void CWinSystemOpenXRAndroid::TryRecover()
{
  // Whatever was created on the lost session is gone with it.
  m_core.TryRecover(
      [this]
      {
        m_xr.ClearFramebuffers();
        return m_xr.Recover();
      });
}

std::unique_ptr<CVideoSync> CWinSystemOpenXRAndroid::GetVideoSync(CVideoReferenceClock* clock)
{
  if (!m_core.IsAvailable())
    return CWinSystemAndroidGLESContext::GetVideoSync(clock);

  return m_core.CreateVideoSync(clock);
}

float CWinSystemOpenXRAndroid::GetFrameLatencyAdjustment()
{
  return m_core.IsAvailable() ? 0.0f : CWinSystemAndroidGLESContext::GetFrameLatencyAdjustment();
}

float CWinSystemOpenXRAndroid::GetDisplayLatency()
{
  return m_core.IsAvailable() ? m_core.GetLatencyMs()
                              : CWinSystemAndroidGLESContext::GetDisplayLatency();
}

float CWinSystemOpenXRAndroid::GetDisplayRefreshRate()
{
  return m_core.IsAvailable() ? m_core.GetRefreshRate() : 0.0f;
}

DEBUG_INFO_RENDER CWinSystemOpenXRAndroid::GetDebugInfo()
{
  return m_core.IsAvailable() ? m_core.GetDebugInfo(m_xr)
                              : CWinSystemAndroidGLESContext::GetDebugInfo();
}

std::string CWinSystemOpenXRAndroid::GetDisplayDebugInfo()
{
  return m_core.IsAvailable() ? m_core.GetDisplayDebugInfo(m_xr) : std::string();
}

} // namespace KODI::WINDOWING::OPENXR

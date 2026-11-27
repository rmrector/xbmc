/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/backends/x11/WinSystemOpenXRX11.h"

#include "ServiceBroker.h"
#include "cores/VideoPlayer/VideoRenderers/DebugInfo.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/log.h"
#include "windowing/GraphicContext.h"
#include "windowing/WindowSystemFactory.h"

#include "system_gl.h"

namespace KODI::WINDOWING::OPENXR
{

void CWinSystemOpenXRX11::Register()
{
  CWindowSystemFactory::RegisterWindowSystem(CreateWinSystem, "openxr");
}

std::unique_ptr<CWinSystemBase> CWinSystemOpenXRX11::CreateWinSystem()
{
  return std::make_unique<CWinSystemOpenXRX11>();
}

bool CWinSystemOpenXRX11::CreateSession()
{
  // X11 creates an EGL context unless GLX was asked for, and the binding below needs GLX.
  if (GetEGLContext() != EGL_NO_CONTEXT || !GetGlxContext())
  {
    CLog::Log(LOGERROR, "OpenXR: the window has no GLX context (try --gl-interface=glx)");
    return false;
  }

  if (!m_xr.Initialize())
    return false;

  if (!m_sessionBinding.Create(m_dpy, m_screen, GetWindow(),
                               static_cast<GLXContext>(GetGlxContext())))
    return false;

  m_xr.SetSessionBinding(m_sessionBinding.Get());
  return m_xr.CreateSession();
}

bool CWinSystemOpenXRX11::CreateNewWindow(const std::string& name,
                                          bool fullScreen,
                                          RESOLUTION_INFO& res)
{
  if (!CWinSystemX11GLContext::CreateNewWindow(name, fullScreen, res))
    return false;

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

bool CWinSystemOpenXRX11::DestroyRenderSystem()
{
  m_core.SetGamepadActive(false);
  m_core.SetAvailable(false);
  m_framebuffer = 0;
  // The framebuffers belong to the context, which is still current here.
  m_xr.ClearFramebuffers();
  return CWinSystemX11GLContext::DestroyRenderSystem();
}

bool CWinSystemOpenXRX11::DestroyWindowSystem()
{
  m_xr.Shutdown();
  return CWinSystemX11GLContext::DestroyWindowSystem();
}

bool CWinSystemOpenXRX11::BeginRender()
{
  if (!CWinSystemX11GLContext::BeginRender())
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

bool CWinSystemOpenXRX11::AttachLayer(XrLayerKind kind)
{
  const auto index = static_cast<size_t>(kind);
  unsigned int& framebuffer = m_acquired[index][m_eye];
  if (framebuffer == 0)
  {
    if (!m_xr.AcquireFramebuffer(kind, m_eye, m_width, m_height, framebuffer))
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

void CWinSystemOpenXRX11::SetStereoMode(RenderStereoMode mode, RenderStereoView view)
{
  // The base version selects GL_BACK, which a framebuffer object does not have.
  if (mode != RenderStereoMode::SEPARATE_EYES)
  {
    CWinSystemX11GLContext::SetStereoMode(mode, view);
    return;
  }

  CRenderSystemBase::SetStereoMode(mode, view);
  if (view == RenderStereoView::OFF || !m_xrAttached)
    return;

  // Each eye has its own images, so the GUI pass of an eye starts on its GUI image.
  m_eye = view == RenderStereoView::RIGHT ? 1 : 0;
  m_currentLayer = XrLayerKind::GUI;
  AttachLayer(XrLayerKind::GUI);
}

float CWinSystemOpenXRX11::GetSeparateEyesShift(float factor)
{
  return m_xr.GetGuiShiftPixels(factor, m_width);
}

int CWinSystemOpenXRX11::GetBufferAge()
{
  return m_xrAttached ? 0 : CWinSystemX11GLContext::GetBufferAge();
}

void CWinSystemOpenXRX11::SetRenderLayer(RenderLayer layer, const CRect& videoRect)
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
    case RenderLayer::GUI:
      break;
  }

  if (!AttachLayer(kind))
    return;
  m_currentLayer = kind;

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

void CWinSystemOpenXRX11::PresentRenderImpl(bool rendered)
{
  if (!m_core.IsAvailable())
  {
    CWinSystemX11GLContext::PresentRenderImpl(rendered);
    return;
  }

  const auto lock = m_core.OnPresent();

  const bool wasAttached = m_xrAttached;
  if (wasAttached)
  {
    RenderStatsPanel();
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
    // The statistics panel is redrawn a few times a second; in between the last image stays.
    if (rendered && wasAttached)
    {
      if (kind == XrLayerKind::STATS_PANEL)
        m_xr.SetLayerVisible(kind, m_statsActive, false);
      else
        m_xr.SetLayerVisible(kind, m_used[i][0], m_used[i][1]);
    }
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
    CWinSystemX11GLContext::PresentRenderImpl(rendered);
}

void CWinSystemOpenXRX11::RenderStatsPanel()
{
  const auto settingsComponent = CServiceBroker::GetSettingsComponent();
  const bool enabled = settingsComponent && settingsComponent->GetSettings()->GetBool(
                                                CSettings::SETTING_VIDEOSCREEN_XRSTATS);
  if (!enabled)
  {
    if (m_statsActive)
      m_stats.Dispose();
    m_statsActive = false;
    return;
  }

  if (!m_core.IsStatsPanelDue())
    return;

  if (!m_statsActive)
  {
    m_stats.Initialize();
    m_statsActive = true;
  }
  m_stats.SetInfo(m_core.GetStatsPanelLines(m_xr));

  m_eye = 0;
  if (!AttachLayer(XrLayerKind::STATS_PANEL))
    return;

  ResetScissors();
  ClearBuffers(0x00000000);

  CGraphicContext& gfx = GetGfxContext();
  CRect rect(0.0f, 0.0f, static_cast<float>(gfx.GetWidth()), static_cast<float>(gfx.GetHeight()));
  CXrBackendCore::DrawStatsBorder(gfx.GetWidth(), gfx.GetHeight());
  m_stats.Render(rect, rect, rect);
}

void CWinSystemOpenXRX11::TryRecover()
{
  // Whatever was created on the lost session is gone with it.
  m_core.TryRecover(
      [this]
      {
        m_xr.ClearFramebuffers();
        return m_xr.Recover();
      });
}

std::unique_ptr<CVideoSync> CWinSystemOpenXRX11::GetVideoSync(CVideoReferenceClock* clock)
{
  if (!m_core.IsAvailable())
    return CWinSystemX11GLContext::GetVideoSync(clock);

  return m_core.CreateVideoSync(clock);
}

float CWinSystemOpenXRX11::GetFrameLatencyAdjustment()
{
  return m_core.IsAvailable() ? 0.0f : CWinSystemX11GLContext::GetFrameLatencyAdjustment();
}

float CWinSystemOpenXRX11::GetDisplayLatency()
{
  return m_core.IsAvailable() ? m_core.GetLatencyMs()
                              : CWinSystemX11GLContext::GetDisplayLatency();
}

float CWinSystemOpenXRX11::GetDisplayRefreshRate()
{
  return m_core.IsAvailable() ? m_core.GetRefreshRate() : 0.0f;
}

DEBUG_INFO_RENDER CWinSystemOpenXRX11::GetDebugInfo()
{
  return m_core.IsAvailable() ? m_core.GetDebugInfo(m_xr)
                              : CWinSystemX11GLContext::GetDebugInfo();
}

} // namespace KODI::WINDOWING::OPENXR

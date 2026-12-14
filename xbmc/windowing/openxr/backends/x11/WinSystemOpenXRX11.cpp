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
  const bool useEgl = GetEGLContext() != EGL_NO_CONTEXT;
  if (!useEgl && !GetGlxContext())
  {
    CLog::Log(LOGERROR, "OpenXR: the window has neither an EGL nor a GLX context");
    return false;
  }

  m_xr.SetUseEgl(useEgl);
  if (!m_xr.Initialize())
    return false;

  if (useEgl)
  {
    if (!m_xr.IsEglExtensionEnabled())
    {
      CLog::Log(LOGERROR, "OpenXR: the runtime lacks XR_MNDX_egl_enable (try --gl-interface=glx)");
      return false;
    }
    if (!m_eglSessionBinding.Create(GetEGLDisplay(), GetEGLConfig(), GetEGLContext()))
      return false;

    m_xr.SetSessionBinding(m_eglSessionBinding.Get());
    return m_xr.CreateSession();
  }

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

  // The headset's GUI is its own size, so the window's and the display's mode are not used for it.
  m_guiSize = {};
  if (available)
  {
    m_guiSize = ComputeGuiSize(CServiceBroker::GetSettingsComponent()->GetSettings()->GetInt(
        CSettings::SETTING_VIDEOSCREEN_XRGUIASPECT));
    if (m_guiSize.width > 0)
      CLog::Log(LOGINFO, "OpenXR: interface {}x{}", m_guiSize.width, m_guiSize.height);
  }

  // No keep-alive thread: it would submit frames from a thread the GL context is not current on.
  if (available)
    m_core.WaitForSessionRunning(m_xr);

  return true;
}

bool CWinSystemOpenXRX11::ResizeWindow(int newWidth, int newHeight, int newLeft, int newTop)
{
  const bool result = CWinSystemX11GLContext::ResizeWindow(newWidth, newHeight, newLeft, newTop);
  ApplyGuiSize();
  return result;
}

void CWinSystemOpenXRX11::FinishWindowResize(int newWidth, int newHeight)
{
  CWinSystemX11GLContext::FinishWindowResize(newWidth, newHeight);
  ApplyGuiSize();
}

bool CWinSystemOpenXRX11::SetFullScreen(bool fullScreen,
                                        RESOLUTION_INFO& res,
                                        bool blankOtherDisplays)
{
  const bool result = CWinSystemX11GLContext::SetFullScreen(fullScreen, res, blankOtherDisplays);
  ApplyGuiSize();
  return result;
}

void CWinSystemOpenXRX11::ApplyGuiSize()
{
  if (m_guiSize.width > 0)
    CRenderSystemGL::ResetRenderSystem(m_guiSize.width, m_guiSize.height);
}

bool CWinSystemOpenXRX11::GetGuiSize(int& width, int& height)
{
  if (m_guiSize.width <= 0)
    return false;

  width = m_guiSize.width;
  height = m_guiSize.height;
  return true;
}

bool CWinSystemOpenXRX11::DestroyRenderSystem()
{
  m_core.SetGamepadActive(false);
  m_core.SetAvailable(false);
  m_framebuffer = 0;
  // The framebuffers and queries belong to the context, which is still current here.
  m_gpuTimer.Release();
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
  if (m_xrAttached)
    m_gpuTimer.BeginFrame();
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

  if (layer == RenderLayer::GUI)
  {
    const CRect picture = GetGfxContext().IsFullScreenVideo() ? videoRect : CRect();
    m_xr.SetVideoRect(picture.x1, picture.y1, picture.Width(), picture.Height());
  }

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
  {
    // Drawing on would put this layer's content into the previous layer's image.
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    m_framebuffer = 0;
    return;
  }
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

  const bool wasAttached = m_xrAttached;
  const auto lock = m_core.OnPresent(rendered && wasAttached);

  if (wasAttached)
  {
    m_core.RenderOverlays(m_xr, [this](XrLayerKind kind, int& width, int& height)
                          { return BeginOverlay(kind, width, height); });
    // The runtime reads the images from its own context.
    glFlush();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    m_framebuffer = 0;
    m_gpuTimer.EndFrame();
    m_xrAttached = false;
  }

  std::vector<float> gpuFrames;
  m_gpuTimer.TakeFinished(gpuFrames);
  m_core.AddGpuTimes(gpuFrames);

  for (size_t i = 0; i < m_acquired.size(); ++i)
  {
    const auto kind = static_cast<XrLayerKind>(i);
    for (int eye = 0; eye < 2; ++eye)
    {
      if (m_acquired[i][eye] != 0)
        m_xr.ReleaseImage(kind, eye);
    }
    // An overlay is redrawn only when due; in between its last image stays.
    if (rendered && wasAttached)
    {
      if (m_core.HasOverlay(kind))
        m_xr.SetLayerVisible(kind, m_core.IsOverlayActive(kind), false);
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
  m_core.UpdateRefreshRate(m_xr);
  m_core.UpdateDashboard(m_xr);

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

bool CWinSystemOpenXRX11::KeepsLastFrame()
{
  return m_core.KeepsLastFrame(m_xr);
}

bool CWinSystemOpenXRX11::PresentUnchangedFrame()
{
  if (!m_core.CanPresentUnchanged(m_xr))
    return false;

  PresentRenderImpl(false);
  return true;
}

bool CWinSystemOpenXRX11::BeginOverlay(XrLayerKind kind, int& width, int& height)
{
  m_eye = 0;
  if (!AttachLayer(kind))
    return false;

  ResetScissors();
  ClearBuffers(0x00000000);

  CGraphicContext& gfx = GetGfxContext();
  width = gfx.GetWidth();
  height = gfx.GetHeight();
  return true;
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

} // namespace KODI::WINDOWING::OPENXR

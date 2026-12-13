/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "cores/VideoPlayer/VideoRenderers/DebugInfo.h"
#include "windowing/android/WinSystemAndroidGLESContext.h"
#include "windowing/openxr/graphics/gl/XrEGLBinding.h"
#include "windowing/openxr/graphics/gl/XrGLGpuTimer.h"
#include "windowing/openxr/graphics/gl/XrGLOutput.h"
#include "windowing/openxr/output/XrBackendCore.h"
#include "windowing/openxr/output/XrGuiSize.h"

#include <array>
#include <memory>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Android windowing that shows the GUI in an OpenXR headset, through the EGL context of
 *        the OpenGL ES window system.
 *
 * Selected by the windowing name "openxr". The Android surface stays for the activity and is
 * used as is when no headset session is running.
 */
class CWinSystemOpenXRAndroid : public CWinSystemAndroidGLESContext
{
public:
  static void Register();
  static std::unique_ptr<CWinSystemBase> CreateWinSystem();

  bool CreateNewWindow(const std::string& name, bool fullScreen, RESOLUTION_INFO& res) override;
  bool ResizeWindow(int newWidth, int newHeight, int newLeft, int newTop) override;
  bool SetFullScreen(bool fullScreen, RESOLUTION_INFO& res, bool blankOtherDisplays) override;
  bool GetGuiSize(int& width, int& height) override;
  bool DestroyRenderSystem() override;
  bool DestroyWindowSystem() override;

  bool BeginRender() override;
  void SetRenderLayer(RenderLayer layer, const CRect& videoRect) override;
  void SetStereoMode(RenderStereoMode mode, RenderStereoView view) override;
  float GetSeparateEyesShift(float factor) override;
  //! The images of a swapchain come back in no fixed order, so nothing of an earlier frame is kept.
  int GetBufferAge() override;
  bool KeepsLastFrame() override;
  bool PresentUnchangedFrame() override;
  //! The framebuffer of the current layer's image while rendering to the headset.
  unsigned int GetDefaultFramebuffer() const override { return m_framebuffer; }

  std::unique_ptr<CVideoSync> GetVideoSync(CVideoReferenceClock* clock) override;
  float GetFrameLatencyAdjustment() override;
  float GetDisplayLatency() override;
  float GetDisplayRefreshRate() override;

protected:
  void PresentRenderImpl(bool rendered) override;
  //! The headset shows the images of the session; the activity's surface is not needed.
  bool UsesNativeWindow() const override { return false; }

private:
  //! Creates the instance and session on the window's EGL context. False if not possible.
  bool CreateSession();

  //! Acquires the image of the layer's current eye if needed and renders into it from now on.
  bool AttachLayer(XrLayerKind kind);

  //! Renders into the image of an overlay's layer, cleared; gives the size of the target.
  bool BeginOverlay(XrLayerKind kind, int& width, int& height);

  //! Creates the session again after it was lost, at the pace the recovery policy allows.
  void TryRecover();

  //! Sets the render system to the GUI size chosen for the headset, after the base class set it to
  //! the window's.
  void ApplyGuiSize();

  //! Size of the GUI chosen at start up; 0 follows the display.
  XrGuiSize m_guiSize;
  CXrGLOutput m_xr{CXrGraphicsBindingGL::Api::GLES};
  CXrEGLSessionBinding m_sessionBinding;
  CXrBackendCore m_core;
  //! Layer that draws are going to; the render thread only.
  XrLayerKind m_currentLayer{XrLayerKind::GUI};
  //! True when this frame renders into the images of the headset session.
  CXrGLGpuTimer m_gpuTimer;
  bool m_xrAttached{false};
  //! Eye being rendered: 0 for the left or both, 1 for the right.
  int m_eye{0};
  //! Framebuffer drawn into, 0 for the window.
  unsigned int m_framebuffer{0};
  //! Framebuffers of the images acquired for the current frame, by layer and eye; 0 if none.
  std::array<std::array<unsigned int, 2>, XR_LAYER_COUNT> m_acquired{};
  //! Layers drawn into during the current frame, by eye.
  std::array<std::array<bool, 2>, XR_LAYER_COUNT> m_used{};
};

} // namespace KODI::WINDOWING::OPENXR

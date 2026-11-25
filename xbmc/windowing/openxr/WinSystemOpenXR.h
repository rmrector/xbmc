/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "XrD3D11Output.h"
#include "XrFrameClock.h"
#include "XrLifecycle.h"
#include "cores/VideoPlayer/VideoRenderers/DebugRenderer.h"
#include "windowing/windows/WinSystemWin32DX.h"

#include <array>
#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <thread>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Windows D3D11 windowing that shows the GUI in an OpenXR headset.
 *
 * Selected with --vr. The desktop window stays for input and is used as is when no
 * headset session is running.
 */
class CWinSystemOpenXR : public CWinSystemWin32DX
{
public:
  static void Register();
  static std::unique_ptr<CWinSystemBase> CreateWinSystem();

  bool CreateNewWindow(const std::string& name, bool fullScreen, RESOLUTION_INFO& res) override;
  bool DestroyRenderSystem() override;
  bool DestroyWindowSystem() override;

  bool BeginRender() override;
  void PresentRenderImpl(bool rendered) override;
  void SetRenderLayer(RenderLayer layer, const CRect& videoRect) override;
  void SetStereoMode(RenderStereoMode mode, RenderStereoView view) override;
  float GetSeparateEyesShift(float factor) override;
  //! The images of a swapchain come back in no fixed order, so nothing of an earlier frame is kept.
  int GetBufferAge() override;

  std::unique_ptr<CVideoSync> GetVideoSync(CVideoReferenceClock* clock) override;
  float GetDisplayLatency() override;
  float GetDisplayRefreshRate() override;
  DEBUG_INFO_RENDER GetDebugInfo() override;
  std::string GetDisplayDebugInfo() override;

private:
  struct Target
  {
    ID3D11Texture2D* texture{nullptr};
    DXGI_FORMAT viewFormat{DXGI_FORMAT_UNKNOWN};
  };

  //! Acquires the image of the layer's current eye if needed and renders into it from now on.
  bool AttachLayer(XrLayerKind kind);

  //! Adds the virtual gamepad while a session runs and removes it afterwards.
  void SetGamepadActive(bool active);

  //! Waits briefly for the runtime to start the session.
  void WaitForSessionRunning();

  //! Keeps the session alive while the render thread is busy elsewhere, e.g. loading the skin.
  void KeepAliveLoop(std::stop_token stop);

  //! Applies the screen size and distance settings.
  void UpdatePlacement();

  //! Draws sample debug text on the debug layer while the preview setting is on.
  void RenderDebugPreview();

  //! Pauses video while the headset is not worn and resumes it afterwards.
  void UpdateAutoPause();

  //! Creates the session again after it was lost, at the pace the recovery policy allows.
  void TryRecover();

  //! Debug values from the session and the frame timer.
  XrDebugStats GetDebugStats();

  CXrD3D11Output m_xr;
  CDebugRenderer m_debugPreview;
  bool m_debugPreviewActive{false};
  std::shared_ptr<CXrFrameTimer> m_frameTimer{std::make_shared<CXrFrameTimer>()};
  CXrAutoPause m_autoPause;
  CXrRecoveryPolicy m_recovery;
  LUID m_adapterLuid{};
  //! Layer that draws are going to; the render thread only.
  XrLayerKind m_currentLayer{XrLayerKind::GUI};
  //! Guards m_xr, m_frameInProgress and m_lastPresent against the keep-alive thread.
  std::mutex m_xrMutex;
  bool m_frameInProgress{false};
  std::chrono::steady_clock::time_point m_lastPresent{std::chrono::steady_clock::now()};
  std::jthread m_keepAlive;
  //! Read by the video reference clock thread.
  std::atomic<bool> m_xrAvailable{false};
  bool m_gamepadActive{false};
  bool m_wasFocused{false};
  //! True when this frame renders into the images of the headset session.
  bool m_xrAttached{false};
  //! Eye being rendered: 0 for the left or both, 1 for the right.
  int m_eye{0};
  //! Images acquired for the current frame, by layer and eye.
  std::array<std::array<Target, 2>, XR_LAYER_COUNT> m_targets;
  //! Layers drawn into during the current frame, by eye.
  std::array<std::array<bool, 2>, XR_LAYER_COUNT> m_used{};
};

} // namespace KODI::WINDOWING::OPENXR

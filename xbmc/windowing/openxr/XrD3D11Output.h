/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "XrApiLoader.h"
#include "XrDebugText.h"
#include "XrDisparity.h"
#include "XrFrameClock.h"
#include "XrGraphicsBindingD3D11.h"
#include "XrInput.h"
#include "XrQuadLayout.h"
#include "XrSession.h"
#include "XrSwapchain.h"

#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace KODI::WINDOWING::OPENXR
{

//! Where the layers sit; lengths in meters.
struct XrPlacement
{
  float screenWidth{3.2f};
  float screenDistance{2.5f};
  LayerOffsets layerOffsets{0.1f, 0.2f};
  //! Width of the debug layer as a fraction of the screen width.
  float debugScale{0.5f};
  //! Space between the screen and the debug layer.
  float debugGap{0.1f};
  //! Position of the debug layer along the screen's height: 0 top, 1 bottom.
  float debugVertical{0.5f};
  //! How strongly a skin depth moves a control towards the viewer.
  float depthComfort{0.3f};
};

/*!
 * \brief Presents Kodi's GUI as a quad layer in an OpenXR session using D3D11.
 *
 * Usage: Initialize() before the D3D11 device exists, CreateSession() once it does, then per
 * frame AcquireImage() / render / ReleaseImage() for each layer in use and SubmitFrame(). Everything that was
 * created from the device must be released with DestroySession() before the device goes away.
 */
class CXrD3D11Output
{
public:
  CXrD3D11Output() = default;
  ~CXrD3D11Output() { Shutdown(); }
  CXrD3D11Output(const CXrD3D11Output&) = delete;
  CXrD3D11Output& operator=(const CXrD3D11Output&) = delete;

  //! Creates the instance and returns the adapter the runtime requires. False if no runtime.
  bool Initialize(LUID& adapterLuid);
  bool CreateSession(ID3D11Device* device);
  void DestroySession();
  void Shutdown();

  //! Receives the gamepad state after every sync while focused, and a neutral one on losing focus.
  using InputCallback = std::function<void(const XrGamepadState&)>;
  void SetInputCallback(InputCallback callback) { m_inputCallback = std::move(callback); }

  //! Receives the timing of every submitted frame.
  using FrameCallback = std::function<void(const XrFrameSample&)>;
  void SetFrameCallback(FrameCallback callback) { m_frameCallback = std::move(callback); }

  //! Placement of the layers; takes effect with the next frame.
  void SetPlacement(const XrPlacement& placement) { m_placement = placement; }

  //! Drains runtime events, which begin and end the session.
  void ProcessEvents();
  //! True while the runtime wants frames.
  bool IsRunning() const { return m_session && m_session->GetState().IsRunning(); }
  bool IsFocused() const { return m_session && m_session->GetState().IsFocused(); }
  //! True while the picture reaches the viewer, i.e. the headset is worn and shows this app.
  bool IsVisible() const { return IsRunning() && m_session->GetState().IsVisible(); }

  //! True when the session or instance was lost and Recover() may bring them back.
  bool CanRecover() const;
  /*!
   * \brief Creates the session again after it was lost, and the instance first if that was lost.
   * \param adapterLuid The adapter \p device was created on.
   * \return False when the runtime is not back, or requires another adapter.
   */
  bool Recover(ID3D11Device* device, const LUID& adapterLuid);

  //! What the debug overlays show; the frame timer adds the refresh rate and latency.
  XrDebugStats GetDebugStats() const;

  /*!
   * \brief Acquires the swapchain image of a layer's eye to render into.
   *
   * The swapchain is recreated when the size changes. Eye 1 is only used by layers rendered per
   * eye.
   */
  bool AcquireImage(XrLayerKind kind,
                    int eye,
                    int width,
                    int height,
                    ID3D11Texture2D*& texture,
                    DXGI_FORMAT& viewFormat);
  void ReleaseImage(XrLayerKind kind, int eye);
  /*!
   * \brief Layers that are not visible are left out of the submitted frames.
   * \param perEye The layer's eyes were rendered separately; otherwise eye 0 is shown to both.
   */
  void SetLayerVisible(XrLayerKind kind, bool visible, bool perEye);

  //! Paces on the runtime and submits the visible layers, reusing their last released images.
  void SubmitFrame();

  //! Left eye shift in pixels of a GUI control with skin depth, for a GUI \p guiWidth pixels wide.
  float GetGuiShiftPixels(float depth, int guiWidth) const;

  //! Drains session events and submits a frame without touching input.
  void KeepAlive();

private:
  struct EyeImages
  {
    std::unique_ptr<CXrSwapchain> swapchain;
    std::vector<ID3D11Texture2D*> images;
    DXGI_FORMAT viewFormat{DXGI_FORMAT_UNKNOWN};
    int width{0};
    int height{0};
    bool hasImage{false};
  };

  struct Layer
  {
    //! Index 0 is the left eye, or both eyes when the layer is not rendered per eye.
    std::array<EyeImages, 2> eyes;
    bool visible{false};
    bool perEye{false};
    std::array<XrCompositionLayerQuad, 2> quads{};
  };

  bool CreateSwapchain(XrLayerKind kind, int eye, int width, int height);
  void ReleaseSessionChildren();
  void UpdateEyeSeparation(XrTime displayTime);
  void PublishFrame(const XrFrameTiming& timing);

  CXrApiLoader m_loader;
  CXrGraphicsBindingD3D11 m_binding;
  XrInstance m_instance{XR_NULL_HANDLE};
  XrSystemId m_systemId{XR_NULL_SYSTEM_ID};

  std::vector<std::string> m_enabledExtensions;

  std::unique_ptr<CXrSession> m_session;
  std::unique_ptr<CXrInput> m_input;
  InputCallback m_inputCallback;
  bool m_inputDelivered{false};
  XrSpace m_space{XR_NULL_HANDLE};
  std::array<Layer, XR_LAYER_COUNT> m_layers;
  bool m_loggedFirstFrame{false};
  FrameCallback m_frameCallback;
  PFN_xrConvertTimeToWin32PerformanceCounterKHR m_convertTime{nullptr};
  //! Written by whichever thread submits a frame, read while rendering.
  std::atomic<float> m_halfIpd{0.032f};
  std::atomic<XrPlacement> m_placement{XrPlacement{}};
  std::atomic<int> m_visibleLayers{0};
};

} // namespace KODI::WINDOWING::OPENXR

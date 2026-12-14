/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/core/XrApiLoader.h"
#include "windowing/openxr/core/XrSession.h"
#include "windowing/openxr/core/XrSwapchain.h"
#include "windowing/openxr/graphics/XrGraphicsBinding.h"
#include "windowing/openxr/input/XrInput.h"
#include "windowing/openxr/output/XrDebugText.h"
#include "windowing/openxr/output/XrDiagnostics.h"
#include "windowing/openxr/output/XrDisparity.h"
#include "windowing/openxr/output/XrPlacement.h"
#include "windowing/openxr/output/XrQuadLayout.h"
#include "windowing/openxr/output/XrSpaceMetrics.h"
#include "windowing/openxr/overlays/XrOverlay.h"
#include "windowing/openxr/timing/XrFrameClock.h"

#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Presents Kodi's layers as quad layers in an OpenXR session.
 *
 * The graphics API specific parts (binding, requirements, time conversion) are supplied by a
 * subclass. Usage: Initialize() before the graphics device exists, CreateSession() once it does,
 * then per frame AcquireImage() / render / ReleaseImage() for each layer in use and SubmitFrame().
 * Everything that was created from the device must be released with DestroySession() before the
 * device goes away.
 */
class CXrOutput
{
public:
  virtual ~CXrOutput() { Shutdown(); }
  CXrOutput(const CXrOutput&) = delete;
  CXrOutput& operator=(const CXrOutput&) = delete;

#if defined(TARGET_ANDROID)
  //! The JavaVM and the activity of the app. Required before Initialize() on Android.
  void SetAndroidContext(void* vm, void* activity)
  {
    m_androidVm = vm;
    m_androidActivity = activity;
    m_loader.SetAndroidContext(vm, activity);
  }
#endif

  //! Creates the instance. False if there is no runtime or the graphics requirements fail.
  bool Initialize();
  bool CreateSession();
  void DestroySession();
  void Shutdown();

  /*!
   * Receives the gamepad state after every sync while focused, and a neutral one on losing focus.
   * The pointers say where each controller's aim is in the other's grip space.
   */
  using InputCallback = std::function<void(const XrGamepadState&, const XrControllerPointers&)>;
  void SetInputCallback(InputCallback callback) { m_inputCallback = std::move(callback); }
  //! Vibrates a controller. Meant for the input callback, while the session is focused.
  void Pulse(XrHand hand, const XrHapticPulse& pulse);

  //! Receives the timing of every submitted frame.
  using FrameCallback = std::function<void(const XrFrameSample&)>;
  void SetFrameCallback(FrameCallback callback) { m_frameCallback = std::move(callback); }

  //! Placement of the layers; takes effect with the next frame.
  void SetPlacement(const XrPlacement& placement) { m_placement = placement; }

  //! Places an overlay's layer and gives the size of its image. Set before frames are submitted;
  //! the other layers use the screen.
  void SetOverlay(XrLayerKind kind, XrPlaceFn placer, std::function<XrExtent2Di()> size)
  {
    m_placers[static_cast<size_t>(kind)] = placer;
    m_overlaySizes[static_cast<size_t>(kind)] = std::move(size);
  }

  //! How visible the panel on the layer is from where the headset looks, 0 to 1; 1 for the layers
  //! that are not attached to a controller.
  float GetOverlayOpacity(XrLayerKind kind) const
  {
    return m_overlayOpacity[static_cast<size_t>(kind)].value;
  }

  //! Drains runtime events, which begin and end the session.
  void ProcessEvents();
  //! True while the runtime wants frames.
  bool IsRunning() const { return m_session && m_session->GetState().IsRunning(); }
  bool IsFocused() const { return m_session && m_session->GetState().IsFocused(); }
  //! True while the picture reaches the viewer, i.e. the headset is worn and shows this app.
  bool IsVisible() const { return IsRunning() && m_session->GetState().IsVisible(); }

  //! True when the runtime can show the background behind the layers; known after Initialize().
  bool SupportsAlphaBlend() const { return m_alphaBlendSupported; }

  //! Runtime name and version, empty until the instance exists.
  const std::string& GetRuntimeName() const { return m_runtimeInfo.runtime; }

  //! True when the session or instance was lost and the subclass's Recover() may bring them back.
  bool CanRecover() const;

  //! What the debug overlays show; the backend adds frame timing, rendering and CPU figures.
  XrDebugStats GetDebugStats() const;

  /*!
   * \brief Acquires the swapchain image of a layer's eye to render into.
   *
   * The swapchain is recreated when the size changes. Eye 1 is only used by layers rendered per
   * eye.
   * \param image Handle of the acquired image, as filled in by the binding.
   * \param format The swapchain format the binding chose.
   */
  bool AcquireImage(XrLayerKind kind,
                    int eye,
                    int width,
                    int height,
                    XrImageHandle& image,
                    int64_t& format);
  void ReleaseImage(XrLayerKind kind, int eye);
  /*!
   * \brief Layers that are not visible are left out of the submitted frames.
   * \param perEye The layer's eyes were rendered separately; otherwise eye 0 is shown to both.
   */
  void SetLayerVisible(XrLayerKind kind, bool visible, bool perEye);
  /*!
   * \brief Where the picture is in the video layer's image, in pixels from the top left.
   *
   * The video layer is submitted cropped to it, so what surrounds the picture shows what is
   * behind the layer. An empty rectangle submits the whole image.
   */
  void SetVideoRect(float x, float y, float width, float height);

  //! Paces on the runtime and submits the visible layers, reusing their last released images.
  void SubmitFrame();

  //! Left eye shift in pixels of a GUI control with skin depth, for a GUI \p guiWidth pixels wide.
  float GetGuiShiftPixels(float depth, int guiWidth) const;

  //! Drains session events and submits a frame without touching input.
  void KeepAlive();

  //! Display rates in Hz the headset offers; empty without XR_FB_display_refresh_rate.
  const std::vector<float>& GetSupportedRefreshRates() const { return m_refreshRates; }
  //! Asks for a display rate, 0 for the runtime's default. False when the runtime refuses.
  bool RequestRefreshRate(float hz);

protected:
  CXrOutput() = default;

  virtual IXrGraphicsBinding& GetBinding() = 0;
  //! Queries what the runtime requires of the graphics device, e.g. the adapter.
  virtual XrResult QueryGraphicsRequirements() = 0;
  //! Extensions enabled when the runtime offers them, besides those every platform uses.
  virtual std::vector<std::string> OptionalExtensions() const { return {}; }
  //! Called once the instance exists and the optional extensions are known.
  virtual void OnInstanceCreated() {}
  /*!
   * \brief Converts a runtime time to the host counter of CurrentHostCounter().
   * \return False when the platform has no conversion.
   */
  virtual bool ConvertToHostCounter(XrTime time, int64_t& counter) const { return false; }
  //! True when rows of a swapchain image count up from the bottom.
  virtual bool ImageOriginIsBottomLeft() const { return false; }

  //! True once the runtime reported the loss of the session or instance and nothing recovered it.
  bool IsSessionLost() const;
  bool IsInstanceLossPending() const;
  bool IsSessionCreated() const { return m_session && m_session->IsCreated(); }
  bool IsExtensionEnabled(const char* name) const;
  XrSystemId GetSystemId() const { return m_systemId; }

  CXrApiLoader m_loader;
  XrInstance m_instance{XR_NULL_HANDLE};

private:
  struct EyeImages
  {
    std::unique_ptr<CXrSwapchain> swapchain;
    std::vector<XrImageHandle> images;
    int64_t format{0};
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
    //! The picture within the image of the video layer; empty when the whole image is shown.
    XrRect2Di picture{};
    std::array<XrCompositionLayerQuad, 2> quads{};
    //! Used instead of the quads while the layer is curved.
    std::array<XrCompositionLayerCylinderKHR, 2> cylinders{};
    //! Used by XrLayerKind::BACKGROUND instead of the quads.
    XrCompositionLayerProjection projection{};
    std::array<XrCompositionLayerProjectionView, 2> projectionViews{};
  };

  bool CreateSwapchain(XrLayerKind kind, int eye, int width, int height);
  void ReleaseSessionChildren();
  void UpdateEyeSeparation(XrTime displayTime);
  void UpdateSpaceInfo(XrTime displayTime);
  void UpdateStageBounds();
  //! True when the space has a valid position and orientation in m_space at \p time.
  bool IsTracked(XrSpace space, XrTime time);
  //! How visible a panel is, from its pose \p quadPose in \p space and the head's position.
  float ComputeOpacityInHead(XrSpace space,
                             const XrPosef& quadPose,
                             XrTime time,
                             float turnScale);
  //! The aim of \p pointing in the grip space of the other controller at the last frame's time.
  std::optional<XrPosef> LocatePointer(XrHand pointing);
  void AddBackgroundLayer(Layer& layer, std::vector<const XrCompositionLayerBaseHeader*>& layers);
  void PublishFrame(const XrFrameTiming& timing);
  void QueryRefreshRates();

  PFN_xrRequestDisplayRefreshRateFB m_requestRefreshRate{nullptr};
  std::vector<float> m_refreshRates;

  XrSystemId m_systemId{XR_NULL_SYSTEM_ID};
  bool m_alphaBlendSupported{false};
#if defined(TARGET_ANDROID)
  void* m_androidVm{nullptr};
  void* m_androidActivity{nullptr};
#endif

  std::vector<std::string> m_enabledExtensions;

  std::unique_ptr<CXrSession> m_session;
  std::unique_ptr<CXrInput> m_input;
  InputCallback m_inputCallback;
  bool m_inputDelivered{false};
  XrSpace m_space{XR_NULL_HANDLE};
  //! Only used to read the head and the floor; null when the runtime has no such space.
  XrSpace m_viewSpace{XR_NULL_HANDLE};
  XrSpace m_floorSpace{XR_NULL_HANDLE};
  XrRuntimeInfo m_runtimeInfo;
  std::array<Layer, XR_LAYER_COUNT> m_layers;
  std::array<XrPlaceFn, XR_LAYER_COUNT> m_placers{};
  std::array<std::function<XrExtent2Di()>, XR_LAYER_COUNT> m_overlaySizes{};
  bool m_loggedFirstFrame{false};
  bool m_loggedAlphaBlend{false};
  //! The views of the frame being submitted; valid when located with a valid position.
  std::array<XrView, 2> m_views{};
  bool m_viewsValid{false};
  FrameCallback m_frameCallback;
  //! Written by whichever thread submits a frame, read while rendering.
  std::atomic<float> m_halfIpd{0.032f};
  std::atomic<XrFovf> m_leftFov{XrFovf{}};
  std::atomic<XrSpaceInfo> m_spaceInfo{XrSpaceInfo{}};
  std::atomic<XrStageInfo> m_stageInfo{XrStageInfo{}};
  std::atomic<XrPlacement> m_placement{XrPlacement{}};
  std::atomic<int> m_visibleLayers{0};
  struct AtomicOpacity
  {
    std::atomic<float> value{1.0f};
  };
  std::array<AtomicOpacity, XR_LAYER_COUNT> m_overlayOpacity;
  //! Predicted display time of the last submitted frame; 0 before the first.
  std::atomic<XrTime> m_lastDisplayTime{0};
};

} // namespace KODI::WINDOWING::OPENXR

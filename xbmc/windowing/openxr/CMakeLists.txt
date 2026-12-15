if(TARGET ${APP_NAME_LC}::OpenXR)
  set(SOURCES core/XrApiLoader.cpp
              core/XrLifecycle.cpp
              core/XrSession.cpp
              core/XrSessionStateMachine.cpp
              core/XrSteamVr.cpp
              core/XrFrameLoop.cpp
              core/XrSwapchain.cpp
              input/PeripheralBusOpenXR.cpp
              input/XrGamepadDriver.cpp
              input/XrInput.cpp
              input/XrBindingsFile.cpp
              output/XrBackendCore.cpp
              output/XrDebugText.cpp
              output/XrDiagnostics.cpp
              output/XrDisparity.cpp
              output/XrGuiSize.cpp
              output/XrIdleFrameGate.cpp
              output/XrOutput.cpp
              output/XrQuadLayout.cpp
              output/XrSpaceMetrics.cpp
              overlays/XrOverlayManager.cpp
              overlays/XrPanelDraw.cpp
              overlays/XrPanelInteraction.cpp
              overlays/XrPanelPointer.cpp
              overlays/XrPanelPose.cpp
              overlays/XrPanelRay.cpp
              overlays/XrPanelVisibility.cpp
              overlays/actions/XrActionPanelGeometry.cpp
              overlays/actions/XrActionPanelOverlay.cpp
              overlays/background/XrBackgroundOverlay.cpp
              overlays/controls/XrControlsPanelGeometry.cpp
              overlays/controls/XrControlsPanelOverlay.cpp
              overlays/stats/XrStatsOverlay.cpp
              overlays/stats/XrStatsPlacement.cpp
              timing/VideoSyncOpenXR.cpp
              timing/XrFrameClock.cpp
              timing/XrGpuTimer.cpp
              timing/XrRateMeter.cpp
              timing/XrRefreshRate.cpp
              graphics/gl/XrGraphicsBindingGL.cpp)

  set(HEADERS core/IXrApi.h
              core/XrAndroid.h
              core/XrApiLoader.h
              core/XrFrameLoop.h
              core/XrLifecycle.h
              core/XrSession.h
              core/XrSessionStateMachine.h
              core/XrSteamVr.h
              core/XrSwapchain.h
              graphics/XrGraphicsBinding.h
              graphics/gl/XrGraphicsBindingGL.h
              input/PeripheralBusOpenXR.h
              input/XrGamepadDriver.h
              input/XrHaptics.h
              input/XrInput.h
              input/XrBindingsFile.h
              input/XrInputBindings.h
              output/XrBackendCore.h
              output/XrDebugText.h
              output/XrDiagnostics.h
              output/XrDisparity.h
              output/XrGuiSize.h
              output/XrIdleFrameGate.h
              output/XrOutput.h
              output/XrPlacement.h
              output/XrQuadLayout.h
              output/XrSpaceMetrics.h
              overlays/XrOverlay.h
              overlays/XrOverlayManager.h
              overlays/XrPanelInteraction.h
              overlays/XrPanelPointer.h
              overlays/XrPanelRay.h
              overlays/XrPanelVisibility.h
              overlays/actions/XrActionPanelGeometry.h
              overlays/actions/XrActionPanelOverlay.h
              overlays/background/XrBackgroundOverlay.h
              overlays/stats/XrStatsOverlay.h
              overlays/stats/XrStatsPlacement.h
              timing/VideoSyncOpenXR.h
              timing/XrFrameClock.h
              timing/XrGpuTimer.h
              timing/XrRateMeter.h
              timing/XrRefreshRate.h)

  if(WIN32)
    list(APPEND SOURCES backends/win32/WinSystemOpenXR.cpp
                        graphics/d3d11/XrD3D11GpuTimer.cpp
                        graphics/d3d11/XrD3D11Output.cpp
                        graphics/d3d11/XrGraphicsBindingD3D11.cpp)
    list(APPEND HEADERS backends/win32/WinSystemOpenXR.h
                        graphics/d3d11/XrD3D11GpuTimer.h
                        graphics/d3d11/XrD3D11Output.h
                        graphics/d3d11/XrGraphicsBindingD3D11.h)
  endif()

  set(XR_GL_BACKEND OFF)
  if(TARGET ${APP_NAME_LC}::X AND TARGET ${APP_NAME_LC}::GLX AND TARGET ${APP_NAME_LC}::OpenGl)
    list(APPEND SOURCES backends/x11/WinSystemOpenXRX11.cpp
                        graphics/gl/XrEGLMNDXBinding.cpp
                        graphics/gl/XrGLXBinding.cpp)
    list(APPEND HEADERS backends/x11/WinSystemOpenXRX11.h
                        graphics/gl/XrEGLMNDXBinding.h
                        graphics/gl/XrGLXBinding.h)
    set(XR_GL_BACKEND ON)
  endif()

  if(CORE_SYSTEM_NAME STREQUAL android)
    list(APPEND SOURCES backends/android/WinSystemOpenXRAndroid.cpp
                        graphics/gl/XrEGLBinding.cpp)
    list(APPEND HEADERS backends/android/WinSystemOpenXRAndroid.h
                        graphics/gl/XrEGLBinding.h)
    set(XR_GL_BACKEND ON)
  endif()

  if(XR_GL_BACKEND)
    list(APPEND SOURCES graphics/gl/XrGLGpuTimer.cpp
                        graphics/gl/XrGLOutput.cpp
                        graphics/gl/XrGLTargets.cpp)
    list(APPEND HEADERS graphics/gl/XrGLGpuTimer.h
                        graphics/gl/XrGLOutput.h
                        graphics/gl/XrGLTargets.h)
  endif()

  core_add_library(windowing_openxr)
endif()

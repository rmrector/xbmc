if(TARGET ${APP_NAME_LC}::OpenXR)
  set(SOURCES core/TestXrFrameLoop.cpp
              core/TestXrLifecycle.cpp
              core/TestXrSession.cpp
              core/TestXrSessionStateMachine.cpp
              core/TestXrSteamVr.cpp
              core/TestXrSwapchain.cpp
              graphics/TestXrGraphicsBindingGL.cpp
              input/TestXrBindingsFile.cpp
              input/TestXrGamepadDriver.cpp
              input/TestXrInput.cpp
              input/TestXrInputBindings.cpp
              output/TestXrDebugText.cpp
              output/TestXrDisparity.cpp
              output/TestXrGuiSize.cpp
              output/TestXrIdleFrameGate.cpp
              output/TestXrQuadLayout.cpp
              output/TestXrSpaceMetrics.cpp
              overlays/TestXrOverlayManager.cpp
              overlays/TestXrPanelInteraction.cpp
              overlays/TestXrPanelPointer.cpp
              overlays/TestXrPanelPose.cpp
              overlays/TestXrPanelVisibility.cpp
              overlays/actions/TestXrActionPanelGeometry.cpp
              overlays/controls/TestXrControlsPanelGeometry.cpp
              overlays/stats/TestXrStatsPlacement.cpp
              timing/TestXrFrameClock.cpp
              timing/TestXrGpuTimer.cpp
              timing/TestXrRateMeter.cpp
              timing/TestXrRefreshRate.cpp)

  set(HEADERS FakeXrApi.h)

  if(WIN32)
    list(APPEND SOURCES graphics/TestXrGraphicsBindingD3D11.cpp)
  endif()

  core_add_test_library(windowing_openxr_test)
endif()

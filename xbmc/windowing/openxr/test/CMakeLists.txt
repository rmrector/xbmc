if(TARGET ${APP_NAME_LC}::OpenXR)
  set(SOURCES TestXrDebugText.cpp
              TestXrDisparity.cpp
              TestXrFrameClock.cpp
              TestXrFrameLoop.cpp
              TestXrGamepadDriver.cpp
              TestXrGraphicsBindingGL.cpp
              TestXrInput.cpp
              TestXrInputBindings.cpp
              TestXrLifecycle.cpp
              TestXrQuadLayout.cpp
              TestXrRateMeter.cpp
              TestXrSession.cpp
              TestXrSessionStateMachine.cpp
              TestXrSwapchain.cpp)

  set(HEADERS FakeXrApi.h)

  if(WIN32)
    list(APPEND SOURCES TestXrGraphicsBindingD3D11.cpp)
  endif()

  core_add_test_library(windowing_openxr_test)
endif()

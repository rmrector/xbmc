if(TARGET ${APP_NAME_LC}::OpenXR)
  set(SOURCES TestXrFrameLoop.cpp
              TestXrSession.cpp
              TestXrSessionStateMachine.cpp
              TestXrSwapchain.cpp)

  set(HEADERS FakeXrApi.h)

  core_add_test_library(windowing_openxr_test)
endif()

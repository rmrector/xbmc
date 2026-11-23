if(TARGET ${APP_NAME_LC}::OpenXR)
  set(SOURCES XrApiLoader.cpp
              XrDiagnostics.cpp
              XrFrameLoop.cpp
              XrSession.cpp
              XrSessionStateMachine.cpp
              XrSwapchain.cpp)

  set(HEADERS IXrApi.h
              XrApiLoader.h
              XrDiagnostics.h
              XrFrameLoop.h
              XrSession.h
              XrSessionStateMachine.h
              XrSwapchain.h)

  core_add_library(windowing_openxr)
endif()

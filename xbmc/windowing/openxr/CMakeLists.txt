if(TARGET ${APP_NAME_LC}::OpenXR)
  set(SOURCES PeripheralBusOpenXR.cpp
              VideoSyncOpenXR.cpp
              XrApiLoader.cpp
              XrBackendCore.cpp
              XrDebugText.cpp
              XrDiagnostics.cpp
              XrDisparity.cpp
              XrFrameClock.cpp
              XrFrameLoop.cpp
              XrGamepadDriver.cpp
              XrGraphicsBindingGL.cpp
              XrInput.cpp
              XrInputBindings.cpp
              XrLifecycle.cpp
              XrOutput.cpp
              XrQuadLayout.cpp
              XrRateMeter.cpp
              XrSession.cpp
              XrSessionStateMachine.cpp
              XrSwapchain.cpp)

  set(HEADERS IXrApi.h
              PeripheralBusOpenXR.h
              VideoSyncOpenXR.h
              XrApiLoader.h
              XrBackendCore.h
              XrDebugText.h
              XrDiagnostics.h
              XrDisparity.h
              XrFrameClock.h
              XrFrameLoop.h
              XrGamepadDriver.h
              XrGraphicsBindingGL.h
              XrInput.h
              XrInputBindings.h
              XrLifecycle.h
              XrOutput.h
              XrQuadLayout.h
              XrRateMeter.h
              XrSession.h
              XrSessionStateMachine.h
              XrSwapchain.h)

  list(APPEND HEADERS XrGraphicsBinding.h)
  if(WIN32)
    list(APPEND SOURCES WinSystemOpenXR.cpp
                        XrD3D11Output.cpp
                        XrGraphicsBindingD3D11.cpp)
    list(APPEND HEADERS WinSystemOpenXR.h
                        XrD3D11Output.h
                        XrGraphicsBindingD3D11.h)
  endif()

  if(TARGET ${APP_NAME_LC}::X AND TARGET ${APP_NAME_LC}::GLX AND TARGET ${APP_NAME_LC}::OpenGl)
    list(APPEND SOURCES WinSystemOpenXRX11.cpp
                        XrGLOutput.cpp
                        XrGLTargets.cpp
                        XrGLXBinding.cpp)
    list(APPEND HEADERS WinSystemOpenXRX11.h
                        XrGLOutput.h
                        XrGLTargets.h
                        XrGLXBinding.h)
  endif()

  core_add_library(windowing_openxr)
endif()

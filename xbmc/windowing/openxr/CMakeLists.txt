if(TARGET ${APP_NAME_LC}::OpenXR)
  set(SOURCES PeripheralBusOpenXR.cpp
              XrApiLoader.cpp
              XrDiagnostics.cpp
              XrDisparity.cpp
              XrFrameLoop.cpp
              XrGamepadDriver.cpp
              XrInput.cpp
              XrInputBindings.cpp
              XrQuadLayout.cpp
              XrSession.cpp
              XrSessionStateMachine.cpp
              XrSwapchain.cpp)

  set(HEADERS IXrApi.h
              PeripheralBusOpenXR.h
              XrApiLoader.h
              XrDiagnostics.h
              XrDisparity.h
              XrFrameLoop.h
              XrGamepadDriver.h
              XrInput.h
              XrInputBindings.h
              XrQuadLayout.h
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

  core_add_library(windowing_openxr)
endif()

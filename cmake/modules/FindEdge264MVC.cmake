#.rst:
# FindEdge264MVC
# --------------
# Finds the edge264-mvc H.264 MVC decoder library
#
# On Windows only the header is used: the library is built with MinGW as a DLL
# that is loaded at runtime from the directory of the executable.
#
# This will define the following target:
#
#   ${APP_NAME_LC}::Edge264MVC - The edge264-mvc library

if(NOT TARGET ${APP_NAME_LC}::${CMAKE_FIND_PACKAGE_NAME})
  include(cmake/scripts/common/ModuleHelpers.cmake)

  macro(buildmacroEdge264MVC)
    set(EDGE264MVC_MAKE_ARGS BUILDTEST=no V=no)

    if(WIN32)
      # The Makefile's compiler check is for POSIX hosts, so claim one
      # The Makefile does not quote its install paths, so install to a path without spaces
      list(APPEND EDGE264MVC_MAKE_ARGS PREFIX=/tmp/edge264mvc HOST_OS=linux OS=windows STATIC=no CC=gcc
                  VARIANTS=x86-64-v2,x86-64-v3 CFLAGS=-march=x86-64)

      find_package(Msys REQUIRED ${SEARCH_QUIET})
      find_program(msys_BASH NAMES sh bash PATHS ${MSYS_INSTALL_PATH}/usr/bin REQUIRED
                             ${${CORE_SYSTEM_NAME}_SEARCH_CONFIG})
      list(JOIN EDGE264MVC_MAKE_ARGS " " EDGE264MVC_MAKE_ARGS_STR)

      # bin/*.dll is copied next to the executable and packaged (cmake/installdata/windows/dlls.txt)
      set(CONFIGURE_COMMAND ${CMAKE_COMMAND} -E true)
      set(BUILD_COMMAND ${CMAKE_COMMAND} -E env MSYSTEM=MINGW64 CHERE_INVOKING=1 ${msys_BASH} --login -c
                        "export PATH=/mingw64/bin:/usr/bin && pacman --noconfirm --needed -S mingw-w64-x86_64-gcc && make ${EDGE264MVC_MAKE_ARGS_STR}")
      set(INSTALL_COMMAND ${CMAKE_COMMAND} -E env MSYSTEM=MINGW64 CHERE_INVOKING=1 ${msys_BASH} --login -c
                          "export PATH=/mingw64/bin:/usr/bin && make ${EDGE264MVC_MAKE_ARGS_STR} install && mkdir -p '${DEPENDS_PATH}/include' '${DEPENDS_PATH}/bin' && cp /tmp/edge264mvc/include/edge264mvc.h '${DEPENDS_PATH}/include/' && cp /tmp/edge264mvc/lib/edge264mvc.2.dll '${DEPENDS_PATH}/bin/'")
      set(${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_INTERFACE_LIB TRUE)
      set(BUILD_BYPRODUCTS ${DEPENDS_PATH}/include/edge264mvc.h
                           ${DEPENDS_PATH}/bin/edge264mvc.2.dll)
    else()
      # Explicit -march: the Makefile defaults to -march=native for native builds
      if(CPU MATCHES "x86_64|AMD64|amd64")
        set(EDGE264MVC_ARCH_FLAGS -march=x86-64)
        set(EDGE264MVC_VARIANTS x86-64-v2,x86-64-v3)
      elseif(CPU MATCHES "aarch64|arm64")
        set(EDGE264MVC_ARCH_FLAGS -march=armv8-a+simd)
        set(EDGE264MVC_VARIANTS "")
      endif()

      if(CORE_SYSTEM_NAME STREQUAL android)
        set(EDGE264MVC_OS android)
        # aligned_alloc is only declared from API 28, memalign is available on all levels.
        # malloc.h fixes the feature macros when included first, so define _GNU_SOURCE
        string(APPEND EDGE264MVC_ARCH_FLAGS " -D_GNU_SOURCE -include malloc.h -Daligned_alloc=memalign -Wno-initializer-overrides")
      elseif(CORE_SYSTEM_NAME STREQUAL osx OR CORE_SYSTEM_NAME STREQUAL darwin_embedded)
        set(EDGE264MVC_OS macos)
      else()
        set(EDGE264MVC_OS linux)
      endif()

      list(APPEND EDGE264MVC_MAKE_ARGS PREFIX=${DEPENDS_PATH} OS=${EDGE264MVC_OS} STATIC=yes CC=${CMAKE_C_COMPILER}
                  "CFLAGS=${CMAKE_C_FLAGS} ${EDGE264MVC_ARCH_FLAGS}" VARIANTS=${EDGE264MVC_VARIANTS})
      if(CORE_SYSTEM_NAME STREQUAL android)
        # The Makefile's default llvm-ar is not on PATH outside the NDK toolchain
        list(APPEND EDGE264MVC_MAKE_ARGS AR=${CMAKE_AR})
      endif()

      if(CMAKE_HOST_SYSTEM_NAME MATCHES "(Free|Net|Open)BSD")
        find_program(MAKE_EXECUTABLE gmake)
      endif()
      find_program(MAKE_EXECUTABLE make REQUIRED)

      set(CONFIGURE_COMMAND ${CMAKE_COMMAND} -E true)
      set(BUILD_COMMAND ${MAKE_EXECUTABLE} ${EDGE264MVC_MAKE_ARGS})
      set(INSTALL_COMMAND ${MAKE_EXECUTABLE} ${EDGE264MVC_MAKE_ARGS} install)
    endif()

    set(BUILD_IN_SOURCE 1)

    BUILD_DEP_TARGET()
  endmacro()

  set(${CMAKE_FIND_PACKAGE_NAME}_MODULE_LC edge264mvc)

  SETUP_BUILD_VARS()

  SETUP_FIND_SPECS()

  SEARCH_EXISTING_PACKAGES()

  if("${${${CMAKE_FIND_PACKAGE_NAME}_SEARCH_NAME}_VERSION}" VERSION_LESS ${${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_VER} AND ENABLE_INTERNAL_EDGE264MVC AND
     NOT (WIN32 AND NOT SDK_TARGET_ARCH MATCHES "x64"))
    message(STATUS "Building ${${CMAKE_FIND_PACKAGE_NAME}_MODULE_LC}: \(version \"${${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_VER}\"\)")
    cmake_language(EVAL CODE "
      buildmacro${CMAKE_FIND_PACKAGE_NAME}()
    ")
  endif()

  if(${${CMAKE_FIND_PACKAGE_NAME}_SEARCH_NAME}_FOUND OR
     (WIN32 AND TARGET ${${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_BUILD_NAME}))
    set(${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_COMPILE_DEFINITIONS HAVE_EDGE264MVC)

    if(TARGET PkgConfig::${${CMAKE_FIND_PACKAGE_NAME}_SEARCH_NAME} AND NOT TARGET ${${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_BUILD_NAME})
      add_library(${APP_NAME_LC}::${CMAKE_FIND_PACKAGE_NAME} ALIAS PkgConfig::${${CMAKE_FIND_PACKAGE_NAME}_SEARCH_NAME})
    else()
      SETUP_BUILD_TARGET()
      add_dependencies(${APP_NAME_LC}::${CMAKE_FIND_PACKAGE_NAME} ${${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_BUILD_NAME})
    endif()

    ADD_TARGET_COMPILE_DEFINITION()

    ADD_MULTICONFIG_BUILDMACRO()
  else()
    if(Edge264MVC_FIND_REQUIRED)
      message(FATAL_ERROR "edge264-mvc not found. You may want to try -DENABLE_INTERNAL_EDGE264MVC=ON")
    endif()
  endif()
endif()

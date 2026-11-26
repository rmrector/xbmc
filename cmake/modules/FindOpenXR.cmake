#.rst:
# FindOpenXR
# ----------
# Finds the OpenXR headers. The OpenXR loader is loaded at runtime and is not linked.
# The internal build also builds the loader so it can be shipped next to the executable.
#
# This will define the following target:
#
#   ${APP_NAME_LC}::OpenXR - The OpenXR headers

if(NOT TARGET ${APP_NAME_LC}::${CMAKE_FIND_PACKAGE_NAME})
  include(cmake/scripts/common/ModuleHelpers.cmake)

  macro(buildmacroOpenXR)
    set(${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_INTERFACE_LIB TRUE)
    set(${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_VERSION ${${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_VER})

    set(CMAKE_ARGS -DBUILD_LOADER=ON
                   -DDYNAMIC_LOADER=ON
                   -DBUILD_API_LAYERS=OFF
                   -DBUILD_TESTS=OFF)
    set(BUILD_BYPRODUCTS ${DEPENDS_PATH}/include/openxr/openxr.h)
    if(WIN32)
      list(APPEND BUILD_BYPRODUCTS ${DEPENDS_PATH}/bin/openxr_loader.dll)
    elseif(CORE_SYSTEM_NAME STREQUAL android)
      list(APPEND BUILD_BYPRODUCTS ${DEPENDS_PATH}/lib/libopenxr_loader.so)
    endif()

    BUILD_DEP_TARGET()
  endmacro()

  set(${CMAKE_FIND_PACKAGE_NAME}_MODULE_LC openxr)

  SETUP_BUILD_VARS()

  SETUP_FIND_SPECS()

  SEARCH_EXISTING_PACKAGES()

  if("${${${CMAKE_FIND_PACKAGE_NAME}_SEARCH_NAME}_VERSION}" VERSION_LESS ${${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_VER} AND ENABLE_INTERNAL_OPENXR)
    message(STATUS "Building ${${CMAKE_FIND_PACKAGE_NAME}_MODULE_LC}: \(version \"${${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_VER}\"\)")
    cmake_language(EVAL CODE "
      buildmacro${CMAKE_FIND_PACKAGE_NAME}()
    ")
  endif()

  if(${${CMAKE_FIND_PACKAGE_NAME}_SEARCH_NAME}_FOUND)
    set(${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_COMPILE_DEFINITIONS HAVE_OPENXR)

    if(TARGET OpenXR::headers AND NOT TARGET ${${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_BUILD_NAME})
      add_library(${APP_NAME_LC}::${CMAKE_FIND_PACKAGE_NAME} ALIAS OpenXR::headers)
    elseif(TARGET PkgConfig::${${CMAKE_FIND_PACKAGE_NAME}_SEARCH_NAME} AND NOT TARGET ${${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_BUILD_NAME})
      add_library(${APP_NAME_LC}::${CMAKE_FIND_PACKAGE_NAME} ALIAS PkgConfig::${${CMAKE_FIND_PACKAGE_NAME}_SEARCH_NAME})
    else()
      SETUP_BUILD_TARGET()
      add_dependencies(${APP_NAME_LC}::${CMAKE_FIND_PACKAGE_NAME} ${${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_BUILD_NAME})
    endif()

    ADD_TARGET_COMPILE_DEFINITION()

    ADD_MULTICONFIG_BUILDMACRO()
  else()
    if(OpenXR_FIND_REQUIRED)
      message(FATAL_ERROR "OpenXR headers not found. You may want to try -DENABLE_INTERNAL_OPENXR=ON")
    endif()
  endif()
endif()

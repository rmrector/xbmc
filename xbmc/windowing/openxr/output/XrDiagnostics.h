/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <string>

#include <openxr/openxr.h>

namespace KODI::WINDOWING::OPENXR
{

class CXrApiLoader;

//! What the runtime says about itself and the headset, for display.
struct XrRuntimeInfo
{
  //! Name and version of the runtime.
  std::string runtime;
  std::string system;
  //! Recommended size of one eye's image.
  int viewWidth{0};
  int viewHeight{0};
};

//! Queries the runtime of a created instance; fields that cannot be read stay empty.
XrRuntimeInfo QueryRuntimeInfo(CXrApiLoader& loader, XrInstance instance, XrSystemId systemId);

//! Whether the runtime offers the alpha blend mode, which lets the background show through.
bool SupportsAlphaBlend(const CXrApiLoader& loader, XrInstance instance, XrSystemId systemId);

//! Logs that OpenXR support is built in. The loader is not touched: it is loaded once, by the output.
void LogOpenXRStatus();

//! Logs the API layers and instance extensions the loader reports.
void LogLoaderInfo(const CXrApiLoader& loader);

//! Logs the runtime, the headset, its views and blend modes of a created instance.
void LogRuntimeInfo(CXrApiLoader& loader, XrInstance instance, XrSystemId systemId);

} // namespace KODI::WINDOWING::OPENXR

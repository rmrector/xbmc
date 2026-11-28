/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace KODI::WINDOWING::OPENXR::STEAMVR
{

//! True when the OpenXR runtime name (XrInstanceProperties::runtimeName) is SteamVR's.
bool IsSteamVrRuntime(const std::string& runtimeName);

//! Where SteamVR's vrcmd tool may be, in order: beside the runtime library, then in its win64 folder.
std::vector<std::filesystem::path> VrcmdCandidates(const std::filesystem::path& libraryPath);

//! Closes SteamVR's dashboard with vrcmd, without waiting. False when vrcmd cannot be started.
bool HideDashboard();

} // namespace KODI::WINDOWING::OPENXR::STEAMVR

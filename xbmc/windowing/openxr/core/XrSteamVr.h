/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <filesystem>
#include <optional>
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

//! Rates in Hz tried through SteamVR's setting; SteamVR cannot list them.
std::vector<float> PreferredRefreshRates();

//! The setting of the app, or the system-wide one when \p appId is empty.
std::string PreferredRefreshRateKey(const std::string& appId);

//! vrcmd arguments that set the preferred refresh rate; empty without a rate.
std::vector<std::string> PreferredRefreshRateArguments(const std::string& appId, float hz);

//! The last number in what vrcmd printed for a setting, e.g. "steamvr.preferredRefreshRate = 90".
std::optional<float> ParseSettingFloat(const std::string& text);

/*!
 * \brief Sets SteamVR's preferred refresh rate, without waiting.
 *
 * For the Steam app that started Kodi, or system-wide (streaming from a PC) when there is none;
 * the system-wide rate is read first and put back by RestorePreferredRefreshRate(). Unlike
 * XR_FB_display_refresh_rate, which the Steam Frame's runtime lists but refuses, it takes effect
 * at once. False when vrcmd cannot be started.
 */
bool SetPreferredRefreshRate(float hz);

//! Puts the system-wide rate back as it was before SetPreferredRefreshRate(); waits for vrcmd.
void RestorePreferredRefreshRate();

} // namespace KODI::WINDOWING::OPENXR::STEAMVR

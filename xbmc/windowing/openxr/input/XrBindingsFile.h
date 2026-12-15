/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace KODI::WINDOWING::OPENXR
{

//! Maps one OpenXR input path to a game controller feature (an entry of XR_INPUT_ACTIONS).
struct XrBinding
{
  std::string path;
  std::string target;
};

//! The suggested bindings of one interaction profile.
struct XrBindingProfile
{
  std::string path;
  //! The profile is left out entirely: no bindings, no fallback, no extensions.
  bool disabled{false};
  //! Extensions the instance needs for the profile.
  std::vector<std::string> extensions;
  std::vector<XrBinding> bindings;
};

struct XrBindingFileText
{
  std::string name;
  std::string content;
};

//! The profile to suggest and, when it came from the user folder, the system one to fall back on.
struct XrProfileChoice
{
  XrBindingProfile primary;
  std::optional<XrBindingProfile> fallback;
};

/*!
 * \brief Parses one file. Bindings with an unknown target or a repeated path are logged and
 *        skipped, as are groups of another type or id.
 * \return The profile, or nothing when the file is not valid XML or names no profile.
 */
std::optional<XrBindingProfile> ParseBindingProfile(std::string_view xml,
                                                    std::string_view fileName);

/*!
 * \brief Parses the files of one folder in file name order. When several define the same
 *        profile the first is used and the rest are logged.
 */
std::vector<XrBindingProfile> ParseBindingFolder(std::vector<XrBindingFileText> files);

/*!
 * \brief A user profile replaces the system one of the same path entirely; profiles only one
 *        folder defines are kept.
 */
std::vector<XrProfileChoice> ChooseProfiles(const std::vector<XrBindingProfile>& system,
                                            const std::vector<XrBindingProfile>& user);

//! Reads system/openxr/bindings and userdata/openxr/bindings.
std::vector<XrProfileChoice> LoadBindingProfiles();

//! Every extension a profile in the choices (or its fallback) asks for.
std::vector<std::string> GetRequiredExtensions(const std::vector<XrProfileChoice>& choices);

} // namespace KODI::WINDOWING::OPENXR

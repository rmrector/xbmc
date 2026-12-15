/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/input/XrBindingsFile.h"

#include "FileItemList.h"
#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "games/controllers/ControllerIDs.h"
#include "utils/URIUtils.h"
#include "utils/log.h"
#include "windowing/openxr/input/XrInputBindings.h"

#include <algorithm>
#include <set>

#include <tinyxml2.h>

namespace KODI::WINDOWING::OPENXR
{

namespace
{
constexpr const char* SYSTEM_FOLDER = "special://xbmc/system/openxr/bindings/";
constexpr const char* USER_FOLDER = "special://userdata/openxr/bindings/";
constexpr const char* CONTROLLER_TYPE = "controller";

bool IsFeature(const std::string& name)
{
  return std::ranges::any_of(XR_INPUT_ACTIONS, [&name](const XrInputAction& action)
                             { return name == action.feature; });
}

std::string Attribute(const tinyxml2::XMLElement& element, const char* name)
{
  const char* value = element.Attribute(name);
  return value ? value : "";
}

void ParseGroup(const tinyxml2::XMLElement& group,
                std::string_view fileName,
                std::set<std::string>& paths,
                XrBindingProfile& profile)
{
  for (const tinyxml2::XMLElement* node = group.FirstChildElement("binding"); node;
       node = node->NextSiblingElement("binding"))
  {
    std::string path = Attribute(*node, "path");
    std::string target = Attribute(*node, "target");
    if (path.empty() || target.empty())
    {
      CLog::Log(LOGWARNING, "OpenXR input: {}: binding without a path or target skipped",
                fileName);
      continue;
    }
    if (!IsFeature(target))
    {
      CLog::Log(LOGWARNING, "OpenXR input: {}: unknown target {} skipped", fileName, target);
      continue;
    }
    if (!paths.insert(path).second)
    {
      CLog::Log(LOGWARNING, "OpenXR input: {}: path {} is bound more than once, repeat skipped",
                fileName, path);
      continue;
    }
    profile.bindings.push_back({std::move(path), std::move(target)});
  }
}

std::vector<XrBindingFileText> ReadFolder(const std::string& url)
{
  std::vector<XrBindingFileText> files;

  CFileItemList items;
  if (!XFILE::CDirectory::GetDirectory(url, items, ".xml", XFILE::DIR_FLAG_DEFAULTS))
    return files;

  for (const auto& item : items)
  {
    if (item->IsFolder())
      continue;

    std::vector<uint8_t> data;
    XFILE::CFile file;
    if (file.LoadFile(item->GetPath(), data) < 0)
    {
      CLog::Log(LOGWARNING, "OpenXR input: unable to read {}", item->GetPath());
      continue;
    }
    files.push_back({URIUtils::GetFileName(item->GetPath()),
                     std::string(reinterpret_cast<const char*>(data.data()), data.size())});
  }
  return files;
}
} // namespace

std::optional<XrBindingProfile> ParseBindingProfile(std::string_view xml,
                                                    std::string_view fileName)
{
  tinyxml2::XMLDocument doc;
  if (doc.Parse(xml.data(), xml.size()) != tinyxml2::XML_SUCCESS)
  {
    CLog::Log(LOGWARNING, "OpenXR input: {} is not valid XML: {}", fileName, doc.ErrorStr());
    return std::nullopt;
  }

  const tinyxml2::XMLElement* root = doc.FirstChildElement("interactionprofile");
  if (!root || Attribute(*root, "path").empty())
  {
    CLog::Log(LOGWARNING, "OpenXR input: {} has no <interactionprofile path=...>", fileName);
    return std::nullopt;
  }

  XrBindingProfile profile;
  profile.path = Attribute(*root, "path");
  profile.disabled = Attribute(*root, "disabled") == "true";

  for (const tinyxml2::XMLElement* node = root->FirstChildElement("requires"); node;
       node = node->NextSiblingElement("requires"))
  {
    std::string extension = Attribute(*node, "extension");
    if (!extension.empty() && std::ranges::find(profile.extensions, extension) ==
                                  profile.extensions.end())
      profile.extensions.push_back(std::move(extension));
  }

  std::set<std::string> paths;
  for (const tinyxml2::XMLElement* group = root->FirstChildElement("bindings"); group;
       group = group->NextSiblingElement("bindings"))
  {
    const std::string type = Attribute(*group, "type");
    const std::string id = Attribute(*group, "id");
    if (type != CONTROLLER_TYPE || id != GAME::DEFAULT_CONTROLLER_ID)
    {
      CLog::Log(LOGWARNING, "OpenXR input: {}: bindings of type '{}' and id '{}' skipped", fileName,
                type, id);
      continue;
    }
    ParseGroup(*group, fileName, paths, profile);
  }

  return profile;
}

std::vector<XrBindingProfile> ParseBindingFolder(std::vector<XrBindingFileText> files)
{
  std::ranges::sort(files, {}, &XrBindingFileText::name);

  std::vector<XrBindingProfile> profiles;
  for (const XrBindingFileText& file : files)
  {
    std::optional<XrBindingProfile> profile = ParseBindingProfile(file.content, file.name);
    if (!profile)
      continue;

    if (std::ranges::any_of(profiles, [&profile](const XrBindingProfile& known)
                            { return known.path == profile->path; }))
    {
      CLog::Log(LOGWARNING, "OpenXR input: {}: profile {} is already defined, file ignored",
                file.name, profile->path);
      continue;
    }
    profiles.push_back(std::move(*profile));
  }
  return profiles;
}

std::vector<XrProfileChoice> ChooseProfiles(const std::vector<XrBindingProfile>& system,
                                            const std::vector<XrBindingProfile>& user)
{
  std::vector<XrProfileChoice> choices;

  for (const XrBindingProfile& profile : system)
  {
    const auto replacement = std::ranges::find(user, profile.path, &XrBindingProfile::path);
    if (replacement == user.end())
      choices.push_back({profile, std::nullopt});
    else
      choices.push_back({*replacement, profile});
  }

  for (const XrBindingProfile& profile : user)
  {
    if (std::ranges::find(system, profile.path, &XrBindingProfile::path) == system.end())
      choices.push_back({profile, std::nullopt});
  }
  return choices;
}

std::vector<XrProfileChoice> LoadBindingProfiles()
{
  return ChooseProfiles(ParseBindingFolder(ReadFolder(SYSTEM_FOLDER)),
                        ParseBindingFolder(ReadFolder(USER_FOLDER)));
}

std::vector<std::string> GetRequiredExtensions(const std::vector<XrProfileChoice>& choices)
{
  std::vector<std::string> extensions;
  const auto add = [&extensions](const XrBindingProfile& profile)
  {
    for (const std::string& extension : profile.extensions)
    {
      if (std::ranges::find(extensions, extension) == extensions.end())
        extensions.push_back(extension);
    }
  };

  for (const XrProfileChoice& choice : choices)
  {
    if (choice.primary.disabled)
      continue;
    add(choice.primary);
    if (choice.fallback)
      add(*choice.fallback);
  }
  return extensions;
}

} // namespace KODI::WINDOWING::OPENXR

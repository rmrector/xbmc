/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/input/XrInputBindings.h"

#include <algorithm>
#include <set>
#include <string>

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
bool EndsWith(const std::string& text, const std::string& suffix)
{
  return text.size() >= suffix.size() &&
         text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

const XrInputAction* FindAction(const std::string& name)
{
  const auto actions = GetInputActions();
  const auto it =
      std::ranges::find_if(actions, [&](const XrInputAction& a) { return name == a.name; });
  return it != actions.end() ? &*it : nullptr;
}
} // namespace

TEST(TestXrInputBindings, ActionNamesAreUniqueAndValid)
{
  std::set<std::string> names;
  for (const XrInputAction& action : GetInputActions())
  {
    EXPECT_TRUE(names.insert(action.name).second) << action.name;
    EXPECT_LT(std::string(action.name).size(), static_cast<size_t>(XR_MAX_ACTION_NAME_SIZE));
    EXPECT_LT(std::string(action.localizedName).size(),
              static_cast<size_t>(XR_MAX_LOCALIZED_ACTION_NAME_SIZE));
    for (const char c : std::string(action.name))
      EXPECT_TRUE((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_') << action.name;
  }
}

TEST(TestXrInputBindings, BindingsReferenceDeclaredActionsWithMatchingComponents)
{
  for (const XrInputProfile& profile : GetInputProfiles())
  {
    std::set<std::string> paths;
    for (const XrInputBinding& binding : profile.bindings)
    {
      const XrInputAction* action = FindAction(binding.action);
      ASSERT_NE(action, nullptr) << profile.path << " " << binding.action;

      const std::string path = binding.path;
      EXPECT_TRUE(paths.insert(path).second) << profile.path << " " << path;

      switch (action->type)
      {
        case XR_ACTION_TYPE_BOOLEAN_INPUT:
          EXPECT_TRUE(EndsWith(path, "/click") || EndsWith(path, "/value"))
              << profile.path << " " << path;
          break;
        case XR_ACTION_TYPE_FLOAT_INPUT:
          EXPECT_TRUE(EndsWith(path, "/value")) << profile.path << " " << path;
          break;
        case XR_ACTION_TYPE_VECTOR2F_INPUT:
          EXPECT_TRUE(EndsWith(path, "/thumbstick")) << profile.path << " " << path;
          break;
        default:
          ADD_FAILURE() << "unexpected action type for " << action->name;
      }
    }
  }
}

TEST(TestXrInputBindings, OnlyTheFrameProfileNeedsAnExtension)
{
  for (const XrInputProfile& profile : GetInputProfiles())
  {
    const std::string path = profile.path;
    if (path == "/interaction_profiles/valve/frame_controller_valve")
      EXPECT_STREQ(profile.extension, XR_VALVE_FRAME_CONTROLLER_EXTENSION);
    else
      EXPECT_EQ(profile.extension, nullptr) << path;
  }
}

TEST(TestXrInputBindings, EveryProfileBindsTheNavigationAndSelectionActions)
{
  for (const XrInputProfile& profile : GetInputProfiles())
  {
    for (const char* required : {"a", "b", "menu", "stick_l", "trigger_l", "trigger_r"})
    {
      EXPECT_TRUE(std::ranges::any_of(profile.bindings, [&](const XrInputBinding& binding)
                                      { return std::string(binding.action) == required; }))
          << profile.path << " " << required;
    }
  }
}

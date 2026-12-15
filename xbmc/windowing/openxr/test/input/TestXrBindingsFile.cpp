/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/input/XrBindingsFile.h"

#include <string>

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
std::string File(const std::string& profile, const std::string& body, const std::string& header = "")
{
  return "<interactionprofile path=\"" + profile + "\">" + header +
         "<bindings type=\"controller\" id=\"game.controller.default\">" + body +
         "</bindings></interactionprofile>";
}

constexpr const char* PROFILE = "/interaction_profiles/test/controller";
constexpr const char* OTHER_PROFILE = "/interaction_profiles/test/other";
} // namespace

TEST(TestXrBindingsFile, ParsesProfileExtensionsAndBindings)
{
  const auto profile = ParseBindingProfile(
      File(PROFILE,
           R"(<binding path="/user/hand/right/input/a/click" target="a"/>
              <binding path="/user/hand/left/input/trigger/value" target="lefttrigger"/>)",
           R"(<requires extension="XR_TEST_one"/><requires extension="XR_TEST_two"/>)"),
      "test.xml");

  ASSERT_TRUE(profile);
  EXPECT_EQ(profile->path, PROFILE);
  EXPECT_EQ(profile->extensions, (std::vector<std::string>{"XR_TEST_one", "XR_TEST_two"}));
  ASSERT_EQ(profile->bindings.size(), 2u);
  EXPECT_EQ(profile->bindings[0].path, "/user/hand/right/input/a/click");
  EXPECT_EQ(profile->bindings[0].target, "a");
  EXPECT_EQ(profile->bindings[1].target, "lefttrigger");
}

TEST(TestXrBindingsFile, RepeatedPathIsIgnored)
{
  const auto profile = ParseBindingProfile(
      File(PROFILE, R"(<binding path="/p/a" target="a"/><binding path="/p/a" target="b"/>)"),
      "test.xml");

  ASSERT_TRUE(profile);
  ASSERT_EQ(profile->bindings.size(), 1u);
  EXPECT_EQ(profile->bindings[0].target, "a");
}

TEST(TestXrBindingsFile, SeveralPathsMayDriveOneTarget)
{
  const auto profile = ParseBindingProfile(
      File(PROFILE, R"(<binding path="/p/l" target="leftbumper"/><binding path="/p/r" target="leftbumper"/>)"),
      "test.xml");

  ASSERT_TRUE(profile);
  EXPECT_EQ(profile->bindings.size(), 2u);
}

TEST(TestXrBindingsFile, UnknownTargetIsSkipped)
{
  const auto profile = ParseBindingProfile(
      File(PROFILE, R"(<binding path="/p/a" target="nothing"/><binding path="/p/b" target="b"/>)"),
      "test.xml");

  ASSERT_TRUE(profile);
  ASSERT_EQ(profile->bindings.size(), 1u);
  EXPECT_EQ(profile->bindings[0].target, "b");
}

TEST(TestXrBindingsFile, UnknownGroupTypeOrIdIsSkipped)
{
  const auto profile = ParseBindingProfile(
      R"(<interactionprofile path="/interaction_profiles/test/controller">
           <bindings type="action" id="game.controller.default"><binding path="/p/a" target="a"/></bindings>
           <bindings type="controller" id="other.controller"><binding path="/p/b" target="b"/></bindings>
           <bindings type="controller" id="game.controller.default"><binding path="/p/x" target="x"/></bindings>
         </interactionprofile>)",
      "test.xml");

  ASSERT_TRUE(profile);
  ASSERT_EQ(profile->bindings.size(), 1u);
  EXPECT_EQ(profile->bindings[0].target, "x");
}

TEST(TestXrBindingsFile, MalformedOrProfilelessFileIsRejected)
{
  EXPECT_FALSE(ParseBindingProfile("<interactionprofile path=\"/x\"><bindings>", "a.xml"));
  EXPECT_FALSE(ParseBindingProfile("<other/>", "b.xml"));
  EXPECT_FALSE(ParseBindingProfile("<interactionprofile/>", "c.xml"));
}

TEST(TestXrBindingsFile, FolderUsesTheFirstFileByNameForAProfile)
{
  const auto profiles = ParseBindingFolder(
      {{"b.xml", File(PROFILE, R"(<binding path="/p/a" target="b"/>)")},
       {"a.xml", File(PROFILE, R"(<binding path="/p/a" target="a"/>)")},
       {"c.xml", File(OTHER_PROFILE, R"(<binding path="/p/a" target="x"/>)")},
       {"d.xml", "not xml"}});

  ASSERT_EQ(profiles.size(), 2u);
  EXPECT_EQ(profiles[0].path, PROFILE);
  EXPECT_EQ(profiles[0].bindings[0].target, "a");
  EXPECT_EQ(profiles[1].path, OTHER_PROFILE);
}

TEST(TestXrBindingsFile, UserFileReplacesTheSystemFileForTheSameProfile)
{
  const auto system = ParseBindingFolder(
      {{"s.xml", File(PROFILE, R"(<binding path="/p/a" target="a"/><binding path="/p/b" target="b"/>)")}});
  const auto user = ParseBindingFolder(
      {{"renamed.xml", File(PROFILE, R"(<binding path="/p/c" target="x"/>)")}});

  const auto choices = ChooseProfiles(system, user);
  ASSERT_EQ(choices.size(), 1u);
  ASSERT_EQ(choices[0].primary.bindings.size(), 1u);
  EXPECT_EQ(choices[0].primary.bindings[0].target, "x");
  ASSERT_TRUE(choices[0].fallback);
  EXPECT_EQ(choices[0].fallback->bindings.size(), 2u);
}

TEST(TestXrBindingsFile, UserOnlyProfileIsAddedAndSystemOnlyIsKept)
{
  const auto system = ParseBindingFolder({{"s.xml", File(PROFILE, R"(<binding path="/p/a" target="a"/>)")}});
  const auto user =
      ParseBindingFolder({{"u.xml", File(OTHER_PROFILE, R"(<binding path="/p/a" target="b"/>)")}});

  const auto choices = ChooseProfiles(system, user);
  ASSERT_EQ(choices.size(), 2u);
  EXPECT_EQ(choices[0].primary.path, PROFILE);
  EXPECT_FALSE(choices[0].fallback);
  EXPECT_EQ(choices[1].primary.path, OTHER_PROFILE);
  EXPECT_FALSE(choices[1].fallback);
}

TEST(TestXrBindingsFile, DisabledUserProfileDropsTheSystemProfileAndItsExtensions)
{
  const auto system = ParseBindingFolder(
      {{"s.xml", File(PROFILE, R"(<binding path="/p/a" target="a"/>)", R"(<requires extension="XR_TEST_one"/>)")}});
  const auto user = ParseBindingFolder(
      {{"u.xml", R"(<interactionprofile path="/interaction_profiles/test/controller" disabled="true"/>)"}});

  const auto choices = ChooseProfiles(system, user);
  ASSERT_EQ(choices.size(), 1u);
  EXPECT_TRUE(choices[0].primary.disabled);
  EXPECT_TRUE(GetRequiredExtensions(choices).empty());
}

TEST(TestXrBindingsFile, RequiredExtensionsCoverPrimaryAndFallback)
{
  const auto system = ParseBindingFolder(
      {{"s.xml", File(PROFILE, "", R"(<requires extension="XR_TEST_one"/>)")}});
  const auto user = ParseBindingFolder(
      {{"u.xml", File(PROFILE, "", R"(<requires extension="XR_TEST_two"/><requires extension="XR_TEST_one"/>)")}});

  EXPECT_EQ(GetRequiredExtensions(ChooseProfiles(system, user)),
            (std::vector<std::string>{"XR_TEST_two", "XR_TEST_one"}));
}

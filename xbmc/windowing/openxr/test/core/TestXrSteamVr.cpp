/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/core/XrSteamVr.h"
#include "windowing/openxr/timing/XrRefreshRate.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

TEST(TestXrSteamVr, RecognisesTheSteamVrRuntimeName)
{
  EXPECT_TRUE(STEAMVR::IsSteamVrRuntime("SteamVR/OpenXR 2.18.4"));
  EXPECT_FALSE(STEAMVR::IsSteamVrRuntime("Oculus"));
  EXPECT_FALSE(STEAMVR::IsSteamVrRuntime(""));
}

TEST(TestXrSteamVr, VrcmdIsLookedForBesideTheLibraryThenInWin64)
{
  const auto candidates = STEAMVR::VrcmdCandidates("/steamvr/bin/vrclient_x64.dll");
  ASSERT_EQ(candidates.size(), 2u);
  EXPECT_EQ(candidates[0].parent_path(), std::filesystem::path("/steamvr/bin"));
  EXPECT_EQ(candidates[1].parent_path(), std::filesystem::path("/steamvr/bin/win64"));
  EXPECT_TRUE(STEAMVR::VrcmdCandidates("").empty());
}

TEST(TestXrSteamVr, PreferredRefreshRateIsSetForTheApp)
{
  const std::vector<std::string> expected{"--set-settings-float",
                                          "steam.app.2147483649.preferredRefreshRate", "72"};
  EXPECT_EQ(STEAMVR::PreferredRefreshRateArguments("2147483649", 72.0f), expected);
}

TEST(TestXrSteamVr, PreferredRefreshRateIsSystemWideWithoutAnApp)
{
  const std::vector<std::string> expected{"--set-settings-float", "steamvr.preferredRefreshRate",
                                          "90"};
  EXPECT_EQ(STEAMVR::PreferredRefreshRateArguments("", 90.0f), expected);
}

TEST(TestXrSteamVr, PreferredRefreshRateNeedsARate)
{
  EXPECT_TRUE(STEAMVR::PreferredRefreshRateArguments("1", 0.0f).empty());
}

TEST(TestXrSteamVr, ParsesWhatVrcmdPrintsForASetting)
{
  EXPECT_FLOAT_EQ(*STEAMVR::ParseSettingFloat("90"), 90.0f);
  EXPECT_FLOAT_EQ(*STEAMVR::ParseSettingFloat("steamvr.preferredRefreshRate = 120.0\n"), 120.0f);
  EXPECT_FLOAT_EQ(*STEAMVR::ParseSettingFloat("steamvr.preferredRefreshRate=72"), 72.0f);
  EXPECT_FLOAT_EQ(*STEAMVR::ParseSettingFloat("steamvr.preferredRefreshRate=90.000008\n"), 90.0f);
  EXPECT_FALSE(STEAMVR::ParseSettingFloat("").has_value());
  EXPECT_FALSE(STEAMVR::ParseSettingFloat("VR_IsHmdPresent returned false").has_value());
}

TEST(TestXrSteamVr, PreferredRefreshRatesMatchCommonFrameRates)
{
  const auto rates = STEAMVR::PreferredRefreshRates();
  EXPECT_EQ(ChooseDisplayRefreshRate(23.976f, rates), 72.0f);
  EXPECT_EQ(ChooseDisplayRefreshRate(30.0f, rates), 90.0f);
  EXPECT_EQ(ChooseDisplayRefreshRate(60.0f, rates), 120.0f);
  EXPECT_EQ(ChooseDisplayRefreshRate(50.0f, rates), 96.0f);
}

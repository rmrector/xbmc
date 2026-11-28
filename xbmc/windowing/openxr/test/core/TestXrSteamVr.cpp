/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/core/XrSteamVr.h"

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

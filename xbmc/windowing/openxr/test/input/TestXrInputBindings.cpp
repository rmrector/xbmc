/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "games/controllers/DefaultController.h"
#include "windowing/openxr/input/XrInputBindings.h"

#include <algorithm>
#include <set>
#include <string>

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

TEST(TestXrInputBindings, ActionNamesAreUniqueAndValid)
{
  std::set<std::string> names;
  for (const XrInputAction& action : GetInputActions())
  {
    EXPECT_TRUE(names.insert(action.feature).second) << action.feature;
    EXPECT_LT(std::string(action.feature).size(), static_cast<size_t>(XR_MAX_ACTION_NAME_SIZE));
    for (const char c : std::string(action.feature))
      EXPECT_TRUE((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_') << action.feature;
  }
}

TEST(TestXrInputBindings, ActionsAreDefaultControllerFeatures)
{
  using KODI::GAME::CDefaultController;
  const std::set<std::string> features{
      CDefaultController::FEATURE_A,
      CDefaultController::FEATURE_B,
      CDefaultController::FEATURE_X,
      CDefaultController::FEATURE_Y,
      CDefaultController::FEATURE_START,
      CDefaultController::FEATURE_BACK,
      CDefaultController::FEATURE_UP,
      CDefaultController::FEATURE_DOWN,
      CDefaultController::FEATURE_LEFT,
      CDefaultController::FEATURE_RIGHT,
      CDefaultController::FEATURE_LEFT_BUMPER,
      CDefaultController::FEATURE_RIGHT_BUMPER,
      CDefaultController::FEATURE_LEFT_THUMB,
      CDefaultController::FEATURE_RIGHT_THUMB,
      CDefaultController::FEATURE_LEFT_TRIGGER,
      CDefaultController::FEATURE_RIGHT_TRIGGER,
      CDefaultController::FEATURE_LEFT_STICK,
      CDefaultController::FEATURE_RIGHT_STICK,
  };

  EXPECT_EQ(features.size(), GetInputActions().size());
  for (const XrInputAction& action : GetInputActions())
    EXPECT_TRUE(features.contains(action.feature)) << action.feature;
}

TEST(TestXrInputBindings, TypeIndexCountsEntriesOfTheSameType)
{
  EXPECT_EQ(XR_GAMEPAD_BUTTON_COUNT, 14u);
  EXPECT_EQ(XR_GAMEPAD_TRIGGER_COUNT, 2u);
  EXPECT_EQ(XR_GAMEPAD_STICK_COUNT, 2u);
  EXPECT_EQ(GetTypeIndex(0), 0u);
  EXPECT_EQ(GetTypeIndex(13), 13u);
  EXPECT_EQ(GetTypeIndex(14), XR_GAMEPAD_LEFT);
  EXPECT_EQ(GetTypeIndex(15), XR_GAMEPAD_RIGHT);
  EXPECT_EQ(GetTypeIndex(16), XR_GAMEPAD_LEFT);
  EXPECT_EQ(GetTypeIndex(17), XR_GAMEPAD_RIGHT);
}

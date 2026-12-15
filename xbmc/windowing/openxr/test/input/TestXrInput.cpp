/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/input/XrBindingsFile.h"
#include "windowing/openxr/input/XrInput.h"
#include "windowing/openxr/input/XrInputBindings.h"
#include "windowing/openxr/test/FakeXrApi.h"

#include <algorithm>

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;
using KODI::WINDOWING::OPENXR::TEST::CFakeXrApi;
using KODI::WINDOWING::OPENXR::TEST::MakeHandle;

namespace
{
constexpr size_t kPoseCount = static_cast<size_t>(XrPose::Count);
constexpr size_t kHapticCount = 2;

const XrInstance kInstance = MakeHandle<XrInstance>(1);
const XrSession kSession = MakeHandle<XrSession>(2);
const std::vector<std::string> kWithValve{"XR_VALVE_frame_controller_interaction"};

constexpr const char* kFrameProfile = "/interaction_profiles/valve/frame_controller_valve";
constexpr const char* kTouchProfile = "/interaction_profiles/oculus/touch_controller";

XrBindingProfile Profile(const char* path, std::vector<std::string> extensions = {})
{
  return {path,
          std::move(extensions),
          {{"/user/hand/right/input/a/click", "a"},
           {"/user/hand/left/input/trigger/value", "lefttrigger"},
           {"/user/hand/left/input/thumbstick", "leftstick"}}};
}

const std::vector<XrProfileChoice> kProfiles{
    {Profile(kFrameProfile, {"XR_VALVE_frame_controller_interaction"}), std::nullopt},
    {Profile(kTouchProfile), std::nullopt}};

bool Contains(const std::vector<std::string>& values, const std::string& value)
{
  return std::ranges::find(values, value) != values.end();
}
} // namespace

TEST(TestXrInput, CreatesEveryActionAndAttachesAfterSuggesting)
{
  CFakeXrApi api;
  CXrInput input(api, kInstance, kSession);
  ASSERT_TRUE(input.Initialize(kWithValve, kProfiles));

  EXPECT_EQ(api.Count("CreateActionSet"), 1);
  EXPECT_EQ(api.actionNames.size(), GetInputActions().size() + kPoseCount + kHapticCount);
  EXPECT_EQ(api.Count("SuggestInteractionProfileBindings"), 2);
  EXPECT_EQ(api.Count("AttachSessionActionSets"), 1);

  const auto lastSuggest = std::ranges::find(api.calls.rbegin(), api.calls.rend(),
                                             "SuggestInteractionProfileBindings");
  const auto attach = std::ranges::find(api.calls, "AttachSessionActionSets");
  ASSERT_NE(attach, api.calls.end());
  ASSERT_NE(lastSuggest, api.calls.rend());
  EXPECT_GT(std::distance(api.calls.begin(), attach),
            std::distance(api.calls.begin(), std::prev(lastSuggest.base())));
}

TEST(TestXrInput, SuggestsTheFrameProfileOnlyWithItsExtension)
{
  {
    CFakeXrApi api;
    CXrInput input(api, kInstance, kSession);
    ASSERT_TRUE(input.Initialize({}, kProfiles));
    EXPECT_FALSE(Contains(api.suggestedProfiles, kFrameProfile));
    EXPECT_TRUE(Contains(api.suggestedProfiles, kTouchProfile));
  }
  {
    CFakeXrApi api;
    CXrInput input(api, kInstance, kSession);
    ASSERT_TRUE(input.Initialize(kWithValve, kProfiles));
    EXPECT_TRUE(Contains(api.suggestedProfiles, kFrameProfile));
    EXPECT_TRUE(Contains(api.suggestedProfiles, kTouchProfile));
  }
}

TEST(TestXrInput, RejectedUserProfileIsReplacedByTheSystemOne)
{
  CFakeXrApi api;
  api.suggestResult = XR_ERROR_PATH_UNSUPPORTED;
  CXrInput input(api, kInstance, kSession);
  const std::vector<XrProfileChoice> profiles{
      {Profile(kTouchProfile), Profile(kTouchProfile)}};
  EXPECT_TRUE(input.Initialize({}, profiles));
  EXPECT_EQ(api.Count("SuggestInteractionProfileBindings"), 2);
}

TEST(TestXrInput, DisabledProfileIsNotSuggestedAndHasNoFallback)
{
  CFakeXrApi api;
  CXrInput input(api, kInstance, kSession);
  XrBindingProfile disabled = Profile(kFrameProfile);
  disabled.disabled = true;
  const std::vector<XrProfileChoice> profiles{{disabled, Profile(kFrameProfile)},
                                              {Profile(kTouchProfile), std::nullopt}};
  EXPECT_TRUE(input.Initialize({}, profiles));
  EXPECT_FALSE(Contains(api.suggestedProfiles, kFrameProfile));
  EXPECT_TRUE(Contains(api.suggestedProfiles, kTouchProfile));
}

TEST(TestXrInput, AcceptedUserProfileIsSuggestedOnce)
{
  CFakeXrApi api;
  CXrInput input(api, kInstance, kSession);
  const std::vector<XrProfileChoice> profiles{
      {Profile(kTouchProfile), Profile(kTouchProfile)}};
  EXPECT_TRUE(input.Initialize({}, profiles));
  EXPECT_EQ(api.Count("SuggestInteractionProfileBindings"), 1);
}

TEST(TestXrInput, RejectedSuggestionStillAttaches)
{
  CFakeXrApi api;
  api.suggestResult = XR_ERROR_PATH_UNSUPPORTED;
  CXrInput input(api, kInstance, kSession);
  EXPECT_TRUE(input.Initialize(kWithValve, kProfiles));
  EXPECT_EQ(api.Count("AttachSessionActionSets"), 1);
}

TEST(TestXrInput, FailedAttachReportsFailureAndDisablesSync)
{
  CFakeXrApi api;
  api.attachResult = XR_ERROR_ACTIONSETS_ALREADY_ATTACHED;
  CXrInput input(api, kInstance, kSession);
  EXPECT_FALSE(input.Initialize(kWithValve, kProfiles));

  input.Sync();
  input.LogBindings();
  EXPECT_EQ(api.Count("SyncActions"), 0);
  EXPECT_EQ(api.Count("GetCurrentInteractionProfile"), 0);
}

TEST(TestXrInput, SyncNeedsAnAttachedSet)
{
  CFakeXrApi api;
  CXrInput input(api, kInstance, kSession);
  input.Sync();
  EXPECT_EQ(api.Count("SyncActions"), 0);

  ASSERT_TRUE(input.Initialize(kWithValve, kProfiles));
  input.Sync();
  EXPECT_EQ(api.Count("SyncActions"), 1);
}

TEST(TestXrInput, DestroysTheActionSetOnce)
{
  CFakeXrApi api;
  {
    CXrInput input(api, kInstance, kSession);
    ASSERT_TRUE(input.Initialize(kWithValve, kProfiles));
  }
  EXPECT_EQ(api.Count("DestroyActionSet"), 1);
}

TEST(TestXrInput, LogsTheActiveProfileAndEveryActionsSources)
{
  CFakeXrApi api;
  api.currentProfiles["/user/hand/left"] = kFrameProfile;
  api.currentProfiles["/user/hand/right"] = kFrameProfile;
  api.boundSources = {"/user/hand/right/input/a/click"};

  CXrInput input(api, kInstance, kSession);
  ASSERT_TRUE(input.Initialize(kWithValve, kProfiles));
  EXPECT_TRUE(input.LogBindings());

  EXPECT_GE(api.Count("GetCurrentInteractionProfile"), 2);
  EXPECT_EQ(api.Count("EnumerateBoundSourcesForAction"),
            static_cast<int>(2 * (GetInputActions().size() + kPoseCount + kHapticCount)));
  EXPECT_EQ(api.Count("GetInputSourceLocalizedName"),
            static_cast<int>(2 * (GetInputActions().size() + kPoseCount + kHapticCount)));
}

TEST(TestXrInput, PoseSpacesExistOnlyAfterAttaching)
{
  CFakeXrApi api;
  CXrInput input(api, kInstance, kSession);
  for (size_t i = 0; i < kPoseCount; ++i)
    EXPECT_EQ(input.GetPoseSpace(static_cast<XrPose>(i)), XR_NULL_HANDLE);

  ASSERT_TRUE(input.Initialize(kWithValve, kProfiles));
  for (size_t i = 0; i < kPoseCount; ++i)
    EXPECT_NE(input.GetPoseSpace(static_cast<XrPose>(i)), XR_NULL_HANDLE);

  const auto attach = std::ranges::find(api.calls, "AttachSessionActionSets");
  const auto space = std::ranges::find(api.calls, "CreateActionSpace");
  ASSERT_NE(space, api.calls.end());
  EXPECT_LT(attach, space);
}

TEST(TestXrInput, EachPoseHasItsOwnActionAndSpace)
{
  CFakeXrApi api;
  CXrInput input(api, kInstance, kSession);
  ASSERT_TRUE(input.Initialize(kWithValve, kProfiles));

  EXPECT_TRUE(Contains(api.actionNames, "left_grip_pose"));
  EXPECT_TRUE(Contains(api.actionNames, "right_grip_pose"));
  EXPECT_TRUE(Contains(api.actionNames, "left_aim_pose"));
  EXPECT_TRUE(Contains(api.actionNames, "right_aim_pose"));
  EXPECT_EQ(api.Count("CreateActionSpace"), static_cast<int>(kPoseCount));
  EXPECT_NE(input.GetPoseSpace(XrPose::LEFT_GRIP), input.GetPoseSpace(XrPose::RIGHT_GRIP));
  EXPECT_NE(input.GetPoseSpace(XrPose::LEFT_GRIP), input.GetPoseSpace(XrPose::LEFT_AIM));
}

TEST(TestXrInput, PulseVibratesTheNamedHandWithTheClampedAmplitude)
{
  CFakeXrApi api;
  CXrInput input(api, kInstance, kSession);
  ASSERT_TRUE(input.Initialize(kWithValve, kProfiles));

  EXPECT_TRUE(input.Pulse(XrHand::LEFT, {0.5f, 20'000'000}));
  EXPECT_TRUE(input.Pulse(XrHand::RIGHT, {3.0f, 10'000'000}));

  ASSERT_EQ(api.haptics.size(), 2u);
  EXPECT_EQ(api.haptics[0].action, "left_haptic");
  EXPECT_FLOAT_EQ(api.haptics[0].amplitude, 0.5f);
  EXPECT_EQ(api.haptics[0].durationNs, 20'000'000);
  EXPECT_EQ(api.haptics[1].action, "right_haptic");
  EXPECT_FLOAT_EQ(api.haptics[1].amplitude, 1.0f);
}

TEST(TestXrInput, CreatesAHapticActionPerHand)
{
  CFakeXrApi api;
  CXrInput input(api, kInstance, kSession);
  ASSERT_TRUE(input.Initialize(kWithValve, kProfiles));

  EXPECT_TRUE(Contains(api.actionNames, "left_haptic"));
  EXPECT_TRUE(Contains(api.actionNames, "right_haptic"));
}

TEST(TestXrInput, DestroysEveryPoseSpace)
{
  CFakeXrApi api;
  {
    CXrInput input(api, kInstance, kSession);
    ASSERT_TRUE(input.Initialize(kWithValve, kProfiles));
  }
  EXPECT_EQ(api.Count("DestroySpace"), static_cast<int>(kPoseCount));
}

TEST(TestXrInput, RepeatedProfileChangesLogOnlyWhatChanged)
{
  CFakeXrApi api;
  api.boundSources = {"/user/hand/right/input/a/click"};
  CXrInput input(api, kInstance, kSession);
  ASSERT_TRUE(input.Initialize(kWithValve, kProfiles));

  // No profile is active yet: one line, and the actions are not listed.
  EXPECT_TRUE(input.LogBindings());
  EXPECT_FALSE(input.LogBindings());
  EXPECT_EQ(api.Count("EnumerateBoundSourcesForAction"), 0);

  api.currentProfiles["/user/hand/left"] = kFrameProfile;
  EXPECT_TRUE(input.LogBindings());
  EXPECT_FALSE(input.LogBindings());
  EXPECT_FALSE(input.LogBindings());

  api.currentProfiles["/user/hand/left"] = kTouchProfile;
  EXPECT_TRUE(input.LogBindings());
}

TEST(TestXrInput, ReadStateIsNeutralBeforeAttach)
{
  CFakeXrApi api;
  api.booleanStates["a"] = true;
  CXrInput input(api, kInstance, kSession);

  const XrGamepadState state = input.ReadState();
  EXPECT_FALSE(state.buttons[0]);
  EXPECT_EQ(api.Count("GetActionStateBoolean"), 0);
}

TEST(TestXrInput, ReadStateMapsEachActionToItsSlot)
{
  CFakeXrApi api;
  CXrInput input(api, kInstance, kSession);
  ASSERT_TRUE(input.Initialize(kWithValve, kProfiles));

  api.booleanStates["a"] = true;
  api.booleanStates["left"] = true;
  api.booleanStates["rightthumb"] = true;
  api.booleanStates["leftbumper"] = false;
  api.floatStates["lefttrigger"] = 0.25f;
  api.floatStates["righttrigger"] = 0.75f;
  api.vectorStates["leftstick"] = {-0.5f, 0.5f};
  api.vectorStates["rightstick"] = {1.0f, -1.0f};

  const XrGamepadState state = input.ReadState();
  EXPECT_TRUE(state.buttons[0]); // a
  EXPECT_TRUE(state.buttons[8]); // left
  EXPECT_TRUE(state.buttons[13]); // rightthumb
  EXPECT_FALSE(state.buttons[10]); // leftbumper
  EXPECT_FALSE(state.buttons[1]); // b
  EXPECT_FLOAT_EQ(state.triggers[XR_GAMEPAD_LEFT], 0.25f);
  EXPECT_FLOAT_EQ(state.triggers[XR_GAMEPAD_RIGHT], 0.75f);
  EXPECT_FLOAT_EQ(state.sticks[XR_GAMEPAD_LEFT].x, -0.5f);
  EXPECT_FLOAT_EQ(state.sticks[XR_GAMEPAD_LEFT].y, 0.5f);
  EXPECT_FLOAT_EQ(state.sticks[XR_GAMEPAD_RIGHT].x, 1.0f);
  EXPECT_FLOAT_EQ(state.sticks[XR_GAMEPAD_RIGHT].y, -1.0f);
}

TEST(TestXrInput, ReadStateTreatsInactiveActionsAsNeutralAndClampsRange)
{
  CFakeXrApi api;
  CXrInput input(api, kInstance, kSession);
  ASSERT_TRUE(input.Initialize(kWithValve, kProfiles));

  api.floatStates["lefttrigger"] = 1.5f;
  api.vectorStates["leftstick"] = {-2.0f, 2.0f};

  const XrGamepadState state = input.ReadState();
  EXPECT_FLOAT_EQ(state.triggers[XR_GAMEPAD_LEFT], 1.0f);
  EXPECT_FLOAT_EQ(state.triggers[XR_GAMEPAD_RIGHT], 0.0f);
  EXPECT_FLOAT_EQ(state.sticks[XR_GAMEPAD_LEFT].x, -1.0f);
  EXPECT_FLOAT_EQ(state.sticks[XR_GAMEPAD_LEFT].y, 1.0f);
  EXPECT_FLOAT_EQ(state.sticks[XR_GAMEPAD_RIGHT].x, 0.0f);
}

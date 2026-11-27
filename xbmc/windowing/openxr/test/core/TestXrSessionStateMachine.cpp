/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/core/XrSessionStateMachine.h"
#include "windowing/openxr/test/FakeXrApi.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;
using KODI::WINDOWING::OPENXR::TEST::CFakeXrApi;

namespace
{
XrSessionAction Feed(CXrSessionStateMachine& machine, XrSessionState state)
{
  CFakeXrApi api;
  api.PushSessionState(state);
  return machine.OnEvent(api.events.front());
}
} // namespace

TEST(TestXrSessionStateMachine, RequestsActionsForLifecycleStates)
{
  CXrSessionStateMachine machine;
  EXPECT_EQ(Feed(machine, XR_SESSION_STATE_IDLE), XrSessionAction::NONE);
  EXPECT_EQ(Feed(machine, XR_SESSION_STATE_READY), XrSessionAction::BEGIN);
  EXPECT_EQ(Feed(machine, XR_SESSION_STATE_SYNCHRONIZED), XrSessionAction::NONE);
  EXPECT_EQ(Feed(machine, XR_SESSION_STATE_VISIBLE), XrSessionAction::NONE);
  EXPECT_EQ(Feed(machine, XR_SESSION_STATE_FOCUSED), XrSessionAction::NONE);
  EXPECT_EQ(Feed(machine, XR_SESSION_STATE_STOPPING), XrSessionAction::END);
  EXPECT_EQ(Feed(machine, XR_SESSION_STATE_EXITING), XrSessionAction::DESTROY);
}

TEST(TestXrSessionStateMachine, TracksVisibilityAndFocus)
{
  CXrSessionStateMachine machine;
  Feed(machine, XR_SESSION_STATE_SYNCHRONIZED);
  EXPECT_FALSE(machine.IsVisible());
  EXPECT_FALSE(machine.IsFocused());

  Feed(machine, XR_SESSION_STATE_VISIBLE);
  EXPECT_TRUE(machine.IsVisible());
  EXPECT_FALSE(machine.IsFocused());

  Feed(machine, XR_SESSION_STATE_FOCUSED);
  EXPECT_TRUE(machine.IsVisible());
  EXPECT_TRUE(machine.IsFocused());
}

TEST(TestXrSessionStateMachine, SessionLossIsRecoverableButExitIsNot)
{
  CXrSessionStateMachine lost;
  EXPECT_EQ(Feed(lost, XR_SESSION_STATE_LOSS_PENDING), XrSessionAction::DESTROY);
  EXPECT_TRUE(lost.IsSessionLost());
  EXPECT_FALSE(lost.IsExiting());

  CXrSessionStateMachine exiting;
  EXPECT_EQ(Feed(exiting, XR_SESSION_STATE_EXITING), XrSessionAction::DESTROY);
  EXPECT_FALSE(exiting.IsSessionLost());
  EXPECT_TRUE(exiting.IsExiting());
}

TEST(TestXrSessionStateMachine, InstanceLossRequestsDestroy)
{
  CFakeXrApi api;
  api.PushInstanceLossPending();

  CXrSessionStateMachine machine;
  EXPECT_EQ(machine.OnEvent(api.events.front()), XrSessionAction::DESTROY);
  EXPECT_TRUE(machine.IsInstanceLossPending());
}

TEST(TestXrSessionStateMachine, IgnoresUnrelatedEvents)
{
  XrEventDataBuffer buffer = XrStruct<XrEventDataBuffer>(XR_TYPE_EVENT_DATA_BUFFER);
  buffer.type = XR_TYPE_EVENT_DATA_USER_PRESENCE_CHANGED_EXT;

  CXrSessionStateMachine machine;
  EXPECT_EQ(machine.OnEvent(buffer), XrSessionAction::NONE);
  EXPECT_EQ(machine.GetState(), XR_SESSION_STATE_UNKNOWN);
}

TEST(TestXrSessionStateMachine, ResetClearsEverything)
{
  CXrSessionStateMachine machine;
  Feed(machine, XR_SESSION_STATE_LOSS_PENDING);
  machine.SetRunning(true);
  machine.Reset();

  EXPECT_FALSE(machine.IsRunning());
  EXPECT_FALSE(machine.IsSessionLost());
  EXPECT_EQ(machine.GetState(), XR_SESSION_STATE_UNKNOWN);
}

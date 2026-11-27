/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/core/XrSession.h"
#include "windowing/openxr/test/FakeXrApi.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;
using KODI::WINDOWING::OPENXR::TEST::CFakeXrApi;
using KODI::WINDOWING::OPENXR::TEST::MakeHandle;

namespace
{
const XrInstance kInstance = MakeHandle<XrInstance>(1);
const XrSessionCreateInfo kCreateInfo = XrStruct<XrSessionCreateInfo>(XR_TYPE_SESSION_CREATE_INFO);

void StartRunning(CFakeXrApi& api, CXrSession& session)
{
  api.PushSessionState(XR_SESSION_STATE_READY);
  session.ProcessEvents();
}
} // namespace

TEST(TestXrSession, BeginsWhenReadyAndEndsWhenStopping)
{
  CFakeXrApi api;
  CXrSession session(api, kInstance);
  ASSERT_EQ(session.Create(kCreateInfo), XR_SUCCESS);

  StartRunning(api, session);
  EXPECT_TRUE(session.GetState().IsRunning());
  EXPECT_EQ(api.Count("BeginSession"), 1);

  api.PushSessionState(XR_SESSION_STATE_STOPPING);
  session.ProcessEvents();
  EXPECT_FALSE(session.GetState().IsRunning());
  EXPECT_EQ(api.Count("EndSession"), 1);
}

TEST(TestXrSession, FailedBeginLeavesSessionNotRunning)
{
  CFakeXrApi api;
  api.beginSessionResult = XR_ERROR_RUNTIME_FAILURE;
  CXrSession session(api, kInstance);
  session.Create(kCreateInfo);

  StartRunning(api, session);
  EXPECT_FALSE(session.GetState().IsRunning());
}

TEST(TestXrSession, FramesOnlyRunWhileRunning)
{
  CFakeXrApi api;
  CXrSession session(api, kInstance);
  session.Create(kCreateInfo);

  EXPECT_EQ(session.RunFrame(XR_ENVIRONMENT_BLEND_MODE_OPAQUE, nullptr),
            XR_ERROR_SESSION_NOT_RUNNING);
  EXPECT_EQ(api.Count("WaitFrame"), 0);

  StartRunning(api, session);
  EXPECT_EQ(session.RunFrame(XR_ENVIRONMENT_BLEND_MODE_OPAQUE, nullptr), XR_SUCCESS);
  EXPECT_EQ(api.Count("EndFrame"), 1);
}

TEST(TestXrSession, ExitingDestroysSessionWithoutEndingAgain)
{
  CFakeXrApi api;
  CXrSession session(api, kInstance);
  session.Create(kCreateInfo);
  StartRunning(api, session);

  api.PushSessionState(XR_SESSION_STATE_STOPPING);
  api.PushSessionState(XR_SESSION_STATE_EXITING);
  session.ProcessEvents();

  EXPECT_FALSE(session.IsCreated());
  EXPECT_EQ(api.Count("EndSession"), 1);
  EXPECT_EQ(api.Count("DestroySession"), 1);
  EXPECT_TRUE(session.GetState().IsExiting());
}

TEST(TestXrSession, RecoversFromSessionLostFromFrameCall)
{
  CFakeXrApi api;
  CXrSession session(api, kInstance);
  session.Create(kCreateInfo);
  StartRunning(api, session);

  api.waitFrameResult = XR_ERROR_SESSION_LOST;
  EXPECT_EQ(session.RunFrame(XR_ENVIRONMENT_BLEND_MODE_OPAQUE, nullptr), XR_ERROR_SESSION_LOST);
  EXPECT_FALSE(session.IsCreated());
  EXPECT_TRUE(session.GetState().IsSessionLost());
  EXPECT_EQ(api.Count("EndSession"), 0);
  EXPECT_EQ(api.Count("DestroySession"), 1);

  api.waitFrameResult = XR_SUCCESS;
  ASSERT_EQ(session.Create(kCreateInfo), XR_SUCCESS);
  EXPECT_FALSE(session.GetState().IsSessionLost());
  StartRunning(api, session);
  EXPECT_EQ(session.RunFrame(XR_ENVIRONMENT_BLEND_MODE_OPAQUE, nullptr), XR_SUCCESS);
}

TEST(TestXrSession, RecoversFromLossPendingEvent)
{
  CFakeXrApi api;
  CXrSession session(api, kInstance);
  session.Create(kCreateInfo);
  StartRunning(api, session);

  api.PushSessionState(XR_SESSION_STATE_LOSS_PENDING);
  session.ProcessEvents();

  EXPECT_FALSE(session.IsCreated());
  EXPECT_TRUE(session.GetState().IsSessionLost());
  EXPECT_EQ(api.Count("EndSession"), 0);
  EXPECT_EQ(session.Create(kCreateInfo), XR_SUCCESS);
}

TEST(TestXrSession, InstanceLossDestroysSessionAndFlagsInstance)
{
  CFakeXrApi api;
  CXrSession session(api, kInstance);
  session.Create(kCreateInfo);
  StartRunning(api, session);

  api.PushInstanceLossPending();
  session.ProcessEvents();

  EXPECT_FALSE(session.IsCreated());
  EXPECT_TRUE(session.GetState().IsInstanceLossPending());
}

TEST(TestXrSession, InstanceLostFromFrameCallFlagsInstance)
{
  CFakeXrApi api;
  CXrSession session(api, kInstance);
  session.Create(kCreateInfo);
  StartRunning(api, session);

  api.waitFrameResult = XR_ERROR_INSTANCE_LOST;
  session.RunFrame(XR_ENVIRONMENT_BLEND_MODE_OPAQUE, nullptr);

  EXPECT_FALSE(session.IsCreated());
  EXPECT_TRUE(session.GetState().IsInstanceLossPending());
}

TEST(TestXrSession, DestructorEndsRunningSessionBeforeDestroying)
{
  CFakeXrApi api;
  {
    CXrSession session(api, kInstance);
    session.Create(kCreateInfo);
    StartRunning(api, session);
  }
  const std::vector<std::string> tail{"EndSession", "DestroySession"};
  ASSERT_GE(api.calls.size(), 2u);
  EXPECT_EQ(std::vector<std::string>(api.calls.end() - 2, api.calls.end()), tail);
}

TEST(TestXrSession, CreateFailsWhenAlreadyCreated)
{
  CFakeXrApi api;
  CXrSession session(api, kInstance);
  ASSERT_EQ(session.Create(kCreateInfo), XR_SUCCESS);
  EXPECT_EQ(session.Create(kCreateInfo), XR_ERROR_CALL_ORDER_INVALID);
  EXPECT_EQ(api.Count("CreateSession"), 1);
}

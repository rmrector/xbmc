/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/core/XrFrameLoop.h"
#include "windowing/openxr/test/FakeXrApi.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;
using KODI::WINDOWING::OPENXR::TEST::CFakeXrApi;
using KODI::WINDOWING::OPENXR::TEST::MakeHandle;

namespace
{
const XrSession kSession = MakeHandle<XrSession>(1);

const std::vector<std::string> kFullFrame{"WaitFrame", "BeginFrame", "EndFrame"};
} // namespace

TEST(TestXrFrameLoop, PairsWaitBeginEnd)
{
  CFakeXrApi api;
  CXrFrameLoop loop;

  EXPECT_EQ(loop.RunFrame(api, kSession, XR_ENVIRONMENT_BLEND_MODE_OPAQUE, nullptr), XR_SUCCESS);
  EXPECT_EQ(api.calls, kFullFrame);
}

TEST(TestXrFrameLoop, EveryWaitIsFollowedByBeginAndEnd)
{
  CFakeXrApi api;
  CXrFrameLoop loop;

  for (int i = 0; i < 5; ++i)
    loop.RunFrame(api, kSession, XR_ENVIRONMENT_BLEND_MODE_OPAQUE, nullptr);

  EXPECT_EQ(api.Count("WaitFrame"), 5);
  EXPECT_EQ(api.Count("BeginFrame"), 5);
  EXPECT_EQ(api.Count("EndFrame"), 5);
}

TEST(TestXrFrameLoop, EndsEmptyFrameWithoutBuildingLayersWhenNotRendering)
{
  CFakeXrApi api;
  api.shouldRender = XR_FALSE;
  CXrFrameLoop loop;

  bool built = false;
  const auto builder = [&built](const XrFrameState&,
                                std::vector<const XrCompositionLayerBaseHeader*>&)
  { built = true; };

  EXPECT_EQ(loop.RunFrame(api, kSession, XR_ENVIRONMENT_BLEND_MODE_OPAQUE, builder), XR_SUCCESS);
  EXPECT_FALSE(built);
  EXPECT_EQ(api.calls, kFullFrame);
  EXPECT_EQ(api.lastLayerCount, 0u);
}

TEST(TestXrFrameLoop, SubmitsBuiltLayers)
{
  CFakeXrApi api;
  CXrFrameLoop loop;

  XrCompositionLayerQuad quad = XrStruct<XrCompositionLayerQuad>(XR_TYPE_COMPOSITION_LAYER_QUAD);
  const auto builder = [&quad](const XrFrameState&,
                               std::vector<const XrCompositionLayerBaseHeader*>& layers)
  { layers.push_back(reinterpret_cast<const XrCompositionLayerBaseHeader*>(&quad)); };

  loop.RunFrame(api, kSession, XR_ENVIRONMENT_BLEND_MODE_OPAQUE, builder);
  EXPECT_EQ(api.lastLayerCount, 1u);
}

TEST(TestXrFrameLoop, WaitFailureSkipsBeginAndEnd)
{
  CFakeXrApi api;
  api.waitFrameResult = XR_ERROR_RUNTIME_FAILURE;
  CXrFrameLoop loop;

  EXPECT_EQ(loop.RunFrame(api, kSession, XR_ENVIRONMENT_BLEND_MODE_OPAQUE, nullptr),
            XR_ERROR_RUNTIME_FAILURE);
  EXPECT_EQ(api.calls, std::vector<std::string>{"WaitFrame"});
}

TEST(TestXrFrameLoop, BeginFailureSkipsEnd)
{
  CFakeXrApi api;
  api.beginFrameResult = XR_ERROR_CALL_ORDER_INVALID;
  CXrFrameLoop loop;

  EXPECT_EQ(loop.RunFrame(api, kSession, XR_ENVIRONMENT_BLEND_MODE_OPAQUE, nullptr),
            XR_ERROR_CALL_ORDER_INVALID);
  EXPECT_EQ(api.Count("EndFrame"), 0);
}

TEST(TestXrFrameLoop, DiscardedFrameIsStillEnded)
{
  CFakeXrApi api;
  api.beginFrameResult = XR_FRAME_DISCARDED;
  CXrFrameLoop loop;

  loop.RunFrame(api, kSession, XR_ENVIRONMENT_BLEND_MODE_OPAQUE, nullptr);
  EXPECT_EQ(api.calls, kFullFrame);
}

TEST(TestXrFrameLoop, PublishesPredictedTiming)
{
  CFakeXrApi api;
  api.predictedDisplayTime = 5000;
  api.predictedDisplayPeriod = 8333333;
  CXrFrameLoop loop;

  loop.RunFrame(api, kSession, XR_ENVIRONMENT_BLEND_MODE_OPAQUE, nullptr);
  EXPECT_EQ(loop.GetTiming().predictedDisplayTime, 5000);
  EXPECT_EQ(loop.GetTiming().predictedDisplayPeriod, 8333333);
}

TEST(TestXrFrameLoop, RecordsHostTimeWhenWaitReturns)
{
  CFakeXrApi api;
  CXrFrameLoop loop;

  EXPECT_EQ(loop.GetTiming().hostTimeAtWait, 0);
  loop.RunFrame(api, kSession, XR_ENVIRONMENT_BLEND_MODE_OPAQUE, nullptr);
  EXPECT_GT(loop.GetTiming().hostTimeAtWait, 0);
}

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrIdleFrameGate.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;
using namespace std::chrono_literals;

namespace
{
const CXrIdleFrameGate::Clock::time_point START{10s};
}

TEST(TestXrIdleFrameGate, NeverSkipsBeforeAFrameWasDrawn)
{
  CXrIdleFrameGate gate;

  EXPECT_FALSE(gate.ShouldSkip({}, START));
}

TEST(TestXrIdleFrameGate, SkipsWhenNothingChanged)
{
  CXrIdleFrameGate gate;
  gate.OnDrawn(START);

  EXPECT_TRUE(gate.ShouldSkip({}, START + 20ms));
}

TEST(TestXrIdleFrameGate, EachDemandForcesAFrame)
{
  CXrIdleFrameGate gate;
  gate.OnDrawn(START);

  XrFrameDemand gui;
  gui.guiDirty = true;
  XrFrameDemand video;
  video.videoFrameDue = true;
  XrFrameDemand overlay;
  overlay.overlayDue = true;

  EXPECT_FALSE(gate.ShouldSkip(gui, START + 20ms));
  EXPECT_FALSE(gate.ShouldSkip(video, START + 20ms));
  EXPECT_FALSE(gate.ShouldSkip(overlay, START + 20ms));
}

TEST(TestXrIdleFrameGate, DrawsAtLeastEveryMaxIdle)
{
  CXrIdleFrameGate gate;
  gate.OnDrawn(START);

  EXPECT_TRUE(gate.ShouldSkip({}, START + CXrIdleFrameGate::MAX_IDLE - 1ms));
  EXPECT_FALSE(gate.ShouldSkip({}, START + CXrIdleFrameGate::MAX_IDLE));
}

TEST(TestXrIdleFrameGate, DrawnFrameRestartsTheInterval)
{
  CXrIdleFrameGate gate;
  gate.OnDrawn(START);
  gate.OnDrawn(START + 400ms);

  EXPECT_TRUE(gate.ShouldSkip({}, START + 800ms));
}

TEST(TestXrIdleFrameGate, InvalidateRequiresADrawnFrameAgain)
{
  CXrIdleFrameGate gate;
  gate.OnDrawn(START);
  gate.Invalidate();

  EXPECT_FALSE(gate.ShouldSkip({}, START + 20ms));

  gate.OnDrawn(START + 30ms);
  EXPECT_TRUE(gate.ShouldSkip({}, START + 40ms));
}

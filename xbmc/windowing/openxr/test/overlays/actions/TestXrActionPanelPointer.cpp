/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/actions/XrActionPanelPointer.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

TEST(TestXrActionPanelPointer, HoverFollowsTheButtonOnlyWhileOnThePanel)
{
  CXrActionPanelPointer pointer;
  EXPECT_EQ(pointer.Update(true, 3, 0.0f).hover, 3);
  EXPECT_EQ(pointer.Update(true, -1, 0.0f).hover, -1);
  EXPECT_EQ(pointer.Update(false, -1, 0.0f).hover, -1);
}

TEST(TestXrActionPanelPointer, TriggerGoingDownOnAButtonPressesOnce)
{
  CXrActionPanelPointer pointer;
  EXPECT_FALSE(pointer.Update(true, 2, 0.2f).press);
  EXPECT_TRUE(pointer.Update(true, 2, 0.9f).press);
  EXPECT_FALSE(pointer.Update(true, 2, 1.0f).press);
  EXPECT_FALSE(pointer.Update(true, 2, 0.5f).press);
  EXPECT_FALSE(pointer.Update(true, 2, 0.0f).press);
  EXPECT_TRUE(pointer.Update(true, 2, 0.9f).press);
}

TEST(TestXrActionPanelPointer, NoPressOnPaddingOrOffThePanel)
{
  CXrActionPanelPointer pointer;
  EXPECT_FALSE(pointer.Update(true, -1, 1.0f).press);
  pointer.Update(true, -1, 0.0f);
  EXPECT_FALSE(pointer.Update(false, -1, 1.0f).press);
}

TEST(TestXrActionPanelPointer, TriggerAlreadyHeldWhenTheRayArrivesDoesNotPress)
{
  CXrActionPanelPointer pointer;
  EXPECT_FALSE(pointer.Update(false, -1, 1.0f).press);
  EXPECT_FALSE(pointer.Update(true, 1, 1.0f).press);
  EXPECT_FALSE(pointer.Update(true, 1, 0.8f).press);
}

TEST(TestXrActionPanelPointer, TriggerIsTakenWhileTheRayIsOnThePanelPaddingIncluded)
{
  CXrActionPanelPointer pointer;
  EXPECT_TRUE(pointer.Update(true, 1, 0.0f).suppressTrigger);
  EXPECT_TRUE(pointer.Update(true, -1, 0.5f).suppressTrigger);
  EXPECT_FALSE(pointer.Update(false, -1, 0.5f).suppressTrigger);
}

TEST(TestXrActionPanelPointer, TriggerPressedOnThePanelStaysTakenUntilReleased)
{
  CXrActionPanelPointer pointer;
  EXPECT_TRUE(pointer.Update(true, 1, 1.0f).suppressTrigger);
  EXPECT_TRUE(pointer.Update(false, -1, 1.0f).suppressTrigger);
  EXPECT_TRUE(pointer.Update(false, -1, 0.4f).suppressTrigger);
  EXPECT_FALSE(pointer.Update(false, -1, 0.1f).suppressTrigger);
  EXPECT_FALSE(pointer.Update(false, -1, 1.0f).suppressTrigger);
}

TEST(TestXrActionPanelPointer, TriggerPressedElsewhereIsNotTakenAfterLeavingTheRay)
{
  CXrActionPanelPointer pointer;
  EXPECT_FALSE(pointer.Update(false, -1, 1.0f).suppressTrigger);
  EXPECT_TRUE(pointer.Update(true, 0, 1.0f).suppressTrigger);
  EXPECT_FALSE(pointer.Update(false, -1, 1.0f).suppressTrigger);
}

TEST(TestXrActionPanelPointer, HysteresisKeepsATriggerNearTheLevelFromRepeating)
{
  CXrActionPanelPointer pointer;
  EXPECT_TRUE(pointer.Update(true, 0, 0.7f).press);
  EXPECT_FALSE(pointer.Update(true, 0, 0.5f).press);
  EXPECT_FALSE(pointer.Update(true, 0, 0.7f).press);
}

TEST(TestXrActionPanelPointer, ResetForgetsAHeldTrigger)
{
  CXrActionPanelPointer pointer;
  pointer.Update(true, 0, 1.0f);
  pointer.Reset();
  EXPECT_FALSE(pointer.Update(false, -1, 0.0f).suppressTrigger);
  EXPECT_TRUE(pointer.Update(true, 0, 1.0f).press);
}

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/actions/XrActionPanelGeometry.h"
#include "windowing/openxr/overlays/controls/XrControlsPanelGeometry.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
bool Inside(const XrRect2Di& inner, const XrExtent2Di& outer)
{
  return inner.offset.x >= 0 && inner.offset.y >= 0 &&
         inner.offset.x + inner.extent.width <= outer.width &&
         inner.offset.y + inner.extent.height <= outer.height;
}

bool Overlap(const XrRect2Di& a, const XrRect2Di& b)
{
  return a.offset.x < b.offset.x + b.extent.width && b.offset.x < a.offset.x + a.extent.width &&
         a.offset.y < b.offset.y + b.extent.height && b.offset.y < a.offset.y + a.extent.height;
}
} // namespace

TEST(TestXrControlsPanelLayout, EverythingIsInsideAndNothingOverlaps)
{
  const XrControlsLayout layout = ComputeControlsLayout(6);
  ASSERT_EQ(layout.buttons.size(), 6u);
  EXPECT_TRUE(Inside(layout.time, layout.size));
  EXPECT_TRUE(Inside(layout.bar, layout.size));
  EXPECT_FALSE(Overlap(layout.time, layout.bar));
  for (size_t i = 0; i < layout.buttons.size(); ++i)
  {
    EXPECT_TRUE(Inside(layout.buttons[i], layout.size));
    EXPECT_FALSE(Overlap(layout.buttons[i], layout.bar));
    EXPECT_GT(layout.buttons[i].extent.width, 0);
    for (size_t j = i + 1; j < layout.buttons.size(); ++j)
      EXPECT_FALSE(Overlap(layout.buttons[i], layout.buttons[j]));
  }
}

TEST(TestXrControlsPanelLayout, ButtonsAreInOrderLeftToRight)
{
  const XrControlsLayout layout = ComputeControlsLayout(6);
  for (size_t i = 1; i < layout.buttons.size(); ++i)
    EXPECT_GT(layout.buttons[i].offset.x, layout.buttons[i - 1].offset.x);
}

TEST(TestXrControlsPanelLayout, IsAsWideAsTheActionPanelAtEveryScale)
{
  for (const float scale : {0.25f, 0.5f, 1.0f})
    EXPECT_EQ(ComputeControlsLayout(6, scale).size.width, ComputePanelLayout(6, scale).size.width);
}

TEST(TestXrControlsPanelLayout, TallTextGetsRowsAndWideLabelsGetButtons)
{
  const XrControlsLayout layout = ComputeControlsLayout(6, 1.0f, 150, 300);
  EXPECT_GE(layout.time.extent.height, 150);
  EXPECT_FALSE(Overlap(layout.time, layout.bar));
  for (const XrRect2Di& button : layout.buttons)
  {
    EXPECT_GE(button.extent.width, 300);
    EXPECT_GE(button.extent.height, 150);
    EXPECT_TRUE(Inside(button, layout.size));
  }
  EXPECT_GE(layout.time.extent.width, 6 * 300);
}

TEST(TestXrControlsPanelLayout, NoButtonsStillHasARow)
{
  const XrControlsLayout layout = ComputeControlsLayout(0);
  EXPECT_TRUE(layout.buttons.empty());
  EXPECT_GT(layout.size.height, layout.bar.offset.y);
}

TEST(TestXrControlsPanelProgress, IsAFractionClampedToTheBar)
{
  EXPECT_FLOAT_EQ(ProgressFraction(30, 120), 0.25f);
  EXPECT_FLOAT_EQ(ProgressFraction(0, 120), 0.0f);
  EXPECT_FLOAT_EQ(ProgressFraction(200, 120), 1.0f);
  EXPECT_FLOAT_EQ(ProgressFraction(-5, 120), 0.0f);
  EXPECT_FLOAT_EQ(ProgressFraction(50, 0), 0.0f);
}

TEST(TestXrControlsPanelPlacement, DefaultsToTheLeftControllerAndUsesTheControlsWidth)
{
  XrOverlayContext context;
  context.placement.controlsWidth = 0.35f;
  context.imageRect = {{0, 0}, ComputeControlsLayout(6).size};
  const XrOverlayPlacement placed = PlaceControlsPanel(context);
  EXPECT_EQ(placed.space, XrOverlaySpace::LEFT_CONTROLLER);
  EXPECT_FLOAT_EQ(placed.quad.size.width, 0.35f);
}

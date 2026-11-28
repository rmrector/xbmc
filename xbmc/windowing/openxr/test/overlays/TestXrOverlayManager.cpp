/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/XrOverlayManager.h"

#include <gtest/gtest.h>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
struct OverlayLog
{
  bool enabled{true};
  bool due{true};
  int draws{0};
  int releases{0};
  XrExtent2Di size{960, 324};
};

class CFakeOverlay : public IXrOverlay
{
public:
  CFakeOverlay(OverlayLog& log, XrLayerKind layer) : m_log(log), m_layer(layer) {}

  XrLayerKind Layer() const override { return m_layer; }
  XrPlaceFn Placer() const override { return nullptr; }
  XrExtent2Di Size() const override { return m_log.size; }
  bool IsEnabled() const override { return m_log.enabled; }
  bool IsDue() const override { return m_log.due; }
  void Draw(const XrOverlayFrame&) override { ++m_log.draws; }
  void Release() override { ++m_log.releases; }

private:
  OverlayLog& m_log;
  XrLayerKind m_layer;
};

struct Fixture
{
  Fixture() { manager.Add(std::make_unique<CFakeOverlay>(log, XrLayerKind::STATS_PANEL)); }

  void Render()
  {
    manager.Render(
        [this](XrLayerKind kind, int& width, int& height)
        {
          began.push_back(kind);
          width = targetWidth;
          height = targetHeight;
          return canBegin;
        },
        {});
  }

  OverlayLog log;
  CXrOverlayManager manager;
  std::vector<XrLayerKind> began;
  bool canBegin{true};
  int targetWidth{1920};
  int targetHeight{1080};
};
} // namespace

TEST(TestXrOverlayManager, DrawsEnabledDueOverlayIntoItsLayer)
{
  Fixture f;
  f.Render();

  ASSERT_EQ(f.began.size(), 1u);
  EXPECT_EQ(f.began[0], XrLayerKind::STATS_PANEL);
  EXPECT_EQ(f.log.draws, 1);
  EXPECT_TRUE(f.manager.IsActive(XrLayerKind::STATS_PANEL));
}

TEST(TestXrOverlayManager, DoesNotDrawIntoATargetSmallerThanTheOverlay)
{
  Fixture f;
  f.targetWidth = 959;
  f.Render();

  EXPECT_EQ(f.log.draws, 0);
  EXPECT_FALSE(f.manager.IsActive(XrLayerKind::STATS_PANEL));
}

TEST(TestXrOverlayManager, DoesNotRedrawWhileNotDueButStaysActive)
{
  Fixture f;
  f.Render();
  f.log.due = false;
  f.Render();

  EXPECT_EQ(f.log.draws, 1);
  EXPECT_EQ(f.began.size(), 1u);
  EXPECT_TRUE(f.manager.IsActive(XrLayerKind::STATS_PANEL));
}

TEST(TestXrOverlayManager, DisabledOverlayIsReleasedOnceAndInactive)
{
  Fixture f;
  f.Render();
  f.log.enabled = false;
  f.Render();
  f.Render();

  EXPECT_EQ(f.log.releases, 1);
  EXPECT_EQ(f.log.draws, 1);
  EXPECT_FALSE(f.manager.IsActive(XrLayerKind::STATS_PANEL));
}

TEST(TestXrOverlayManager, NeverDrawnOverlayIsNotReleased)
{
  Fixture f;
  f.log.enabled = false;
  f.Render();

  EXPECT_EQ(f.log.releases, 0);
}

TEST(TestXrOverlayManager, FailedBeginDrawsNothingAndStaysInactive)
{
  Fixture f;
  f.canBegin = false;
  f.Render();

  EXPECT_EQ(f.log.draws, 0);
  EXPECT_FALSE(f.manager.IsActive(XrLayerKind::STATS_PANEL));
}

TEST(TestXrOverlayManager, ReenabledOverlayDrawsAgain)
{
  Fixture f;
  f.Render();
  f.log.enabled = false;
  f.Render();
  f.log.enabled = true;
  f.Render();

  EXPECT_EQ(f.log.draws, 2);
  EXPECT_TRUE(f.manager.IsActive(XrLayerKind::STATS_PANEL));
}

TEST(TestXrOverlayManager, NeedsAFrameWhileAnEnabledOverlayIsDue)
{
  Fixture f;

  EXPECT_TRUE(f.manager.NeedsFrame());
  f.log.due = false;
  EXPECT_FALSE(f.manager.NeedsFrame());
}

TEST(TestXrOverlayManager, NeedsAFrameToReleaseAnOverlayThatWasDisabled)
{
  Fixture f;
  f.Render();
  f.log.due = false;
  f.log.enabled = false;

  EXPECT_TRUE(f.manager.NeedsFrame());
  f.Render();
  EXPECT_FALSE(f.manager.NeedsFrame());
}

TEST(TestXrOverlayManager, DisabledOverlayThatNeverDrewNeedsNoFrame)
{
  Fixture f;
  f.log.enabled = false;

  EXPECT_FALSE(f.manager.NeedsFrame());
}

TEST(TestXrOverlayManager, KnowsWhichLayersHaveAnOverlay)
{
  Fixture f;

  EXPECT_TRUE(f.manager.HasOverlay(XrLayerKind::STATS_PANEL));
  EXPECT_FALSE(f.manager.HasOverlay(XrLayerKind::GUI));
  EXPECT_FALSE(f.manager.IsActive(XrLayerKind::GUI));
}

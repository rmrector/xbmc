/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/input/XrHaptics.h"
#include "windowing/openxr/input/XrInputBindings.h"
#include "windowing/openxr/output/XrPlacement.h"
#include "windowing/openxr/overlays/XrOverlay.h"
#include "windowing/openxr/overlays/XrPanelInteraction.h"
#include "windowing/openxr/overlays/controls/XrControlsPanelGeometry.h"

#include <optional>
#include <string>

namespace KODI::WINDOWING::OPENXR
{

//! Playback buttons, the time and a progress bar on a controller, shown while something plays and
//! videoscreen.xrcontrols is set.
class CXrControlsPanelOverlay : public IXrOverlay
{
public:
  CXrControlsPanelOverlay();

  XrLayerKind Layer() const override { return XrLayerKind::CONTROLS_PANEL; }
  XrPlaceFn Placer() const override;
  XrExtent2Di Size() const override { return Layout().size; }

  bool IsEnabled() const override;
  bool IsDue() const override;
  void Draw(const XrOverlayFrame& frame) override;
  void Release() override;

  //! Points at the buttons and presses them, as CXrActionPanelOverlay::Process does.
  XrGamepadState Process(const XrGamepadState& state,
                         const XrControllerPointers& pointers,
                         const XrPlacement& placement,
                         const XrHapticSink& haptics);

private:
  struct PlaybackState
  {
    bool paused{false};
    int64_t timeMs{0};
    int64_t totalMs{0};
    bool operator==(const PlaybackState&) const = default;
  };

  const XrControlsLayout& Layout() const;
  static PlaybackState ReadPlaybackState();
  static std::string ButtonLabel(size_t index, bool paused);

  mutable XrControlsLayout m_layout;
  mutable float m_scale{0.0f};
  mutable int m_textHeight{0};
  mutable int m_minButtonWidth{0};
  mutable bool m_layoutChanged{false};
  CXrPanelInteraction m_interaction{PointingHand(XrPlacement{}.controlsMount.hand)};
  XrHand m_pointingHand{PointingHand(XrPlacement{}.controlsMount.hand)};
  int m_hover{-1};
  int m_drawnHover{-1};
  int m_pressed{-1};
  int m_drawnPressed{-1};
  std::optional<XrVector2f> m_hit;
  std::optional<XrVector2f> m_drawnHit;
  PlaybackState m_drawnState;
  bool m_drawnWithFont{false};
};

} // namespace KODI::WINDOWING::OPENXR

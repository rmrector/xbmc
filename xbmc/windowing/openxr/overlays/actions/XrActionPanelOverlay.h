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
#include "windowing/openxr/overlays/actions/XrActionPanelGeometry.h"

#include <optional>

namespace KODI::WINDOWING::OPENXR
{

//! Kodi actions as buttons on a controller, on while videoscreen.xractions is set.
class CXrActionPanelOverlay : public IXrOverlay
{
public:
  CXrActionPanelOverlay();

  XrLayerKind Layer() const override { return XrLayerKind::ACTION_PANEL; }
  XrPlaceFn Placer() const override;
  XrExtent2Di Size() const override { return Layout().size; }

  bool IsEnabled() const override;
  bool IsDue() const override;
  void Draw(const XrOverlayFrame& frame) override;
  void Release() override;

  /*!
   * \brief Points at the buttons and presses them. Render thread only.
   * \param state The gamepad state of the frame.
   * \param pointers The aim of each controller in the other's grip space.
   * \param haptics Where the pointing controller's pulses go.
   * \return The state to deliver: the pointing controller's trigger is taken while the ray is on
   *         the panel.
   */
  XrGamepadState Process(const XrGamepadState& state,
                         const XrControllerPointers& pointers,
                         const XrPlacement& placement,
                         const XrHapticSink& haptics);

private:
  //! The layout for the current GUI height. Skin fonts are rasterized in proportion to it, so
  //! everything else is sized in proportion too.
  const XrPanelLayout& Layout() const;

  mutable XrPanelLayout m_layout;
  mutable float m_scale{0.0f};
  mutable bool m_layoutChanged{false};
  CXrPanelInteraction m_interaction{PointingHand(XrPlacement{}.actionsMount.hand)};
  XrHand m_pointingHand{PointingHand(XrPlacement{}.actionsMount.hand)};
  int m_hover{-1};
  int m_drawnHover{-1};
  int m_pressed{-1};
  int m_drawnPressed{-1};
  //! Where the ray lands, in panel pixels.
  std::optional<XrVector2f> m_hit;
  std::optional<XrVector2f> m_drawnHit;
  bool m_drawnWithFont{false};
};

} // namespace KODI::WINDOWING::OPENXR

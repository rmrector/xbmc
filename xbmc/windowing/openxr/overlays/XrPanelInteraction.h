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
#include "windowing/openxr/overlays/XrOverlay.h"
#include "windowing/openxr/overlays/XrPanelPointer.h"

#include <optional>
#include <span>

namespace KODI::WINDOWING::OPENXR
{

struct XrPanelInteractionResult
{
  //! The gamepad state to deliver: the pointing hand's trigger is zeroed while the panel has it.
  XrGamepadState state;
  XrPointerResult pointer;
};

/*!
 * \brief What an interactive overlay needs around CXrPanelPointer: the pointing hand's ray on the
 *        panel's quad, its trigger, and a haptic pulse for what happened.
 *
 * A panel on either controller uses one: it is told which hand points at it and gets the other
 * controller's grip space from the caller. Placement, drawing and what a target does stay with
 * the overlay.
 */
class CXrPanelInteraction
{
public:
  //! \param pointingHand The controller whose aim ray and trigger operate the panel.
  explicit CXrPanelInteraction(XrHand pointingHand) : m_hand(pointingHand) {}

  /*!
   * \param state The gamepad state of the frame.
   * \param pointer The pointing hand's aim pose in the panel controller's grip space, when both
   *        are tracked.
   * \param quad The panel's quad in that same space.
   * \param size The panel's size in pixels.
   * \param targets The targets in panel pixels.
   * \param time Seconds on a steady clock.
   * \param haptics Where pulses go; may be empty.
   * \param tuning Scaling of the pulses.
   */
  XrPanelInteractionResult Update(const XrGamepadState& state,
                                  const std::optional<XrPosef>& pointer,
                                  const GuiQuad& quad,
                                  XrExtent2Di size,
                                  std::span<const XrRect2Di> targets,
                                  double time,
                                  const XrHapticSink& haptics,
                                  const XrHapticTuning& tuning = {});
  void Reset() { m_pointer.Reset(); }

private:
  XrHand m_hand;
  CXrPanelPointer m_pointer;
};

} // namespace KODI::WINDOWING::OPENXR

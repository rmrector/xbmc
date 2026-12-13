/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/input/XrHaptics.h"

#include <deque>
#include <optional>
#include <span>

#include <openxr/openxr.h>

namespace KODI::WINDOWING::OPENXR
{

enum class XrPointerEvent
{
  NONE,
  HOVER_ENTER,
  PRESS,
  //! The trigger was released on the target it went down on.
  ACTIVATE,
  //! The ray drifted too far from the target while the trigger was held.
  CANCEL,
};

struct XrPointerInput
{
  //! The targets in panel pixels. Their indexes are what the result names.
  std::span<const XrRect2Di> targets;
  //! The panel's size in pixels.
  XrExtent2Di size{};
  //! Where the ray meets the panel's plane, in panel pixels. It may lie outside the panel.
  std::optional<XrVector2f> hit;
  //! The trigger value, 0..1.
  float trigger{0.0f};
  //! Seconds on any steady clock.
  double time{0.0};
};

struct XrPointerResult
{
  //! The target under the ray, or the pressed one while it is held. -1 for none.
  int hover{-1};
  //! The target the trigger went down on and is still held, or -1.
  int pressed{-1};
  //! The target activated this update, or -1.
  int activated{-1};
  //! At most one per update, in the order ACTIVATE, CANCEL, PRESS, HOVER_ENTER.
  XrPointerEvent event{XrPointerEvent::NONE};
  //! The ray is on the panel, padding included.
  bool onPanel{false};
  //! The trigger must not reach the gamepad.
  bool suppressTrigger{false};
  //! Where to draw the ray's dot, in panel pixels: the hit on the panel, kept inside the pressed
  //! target while it is held.
  std::optional<XrVector2f> cursor;
};

//! The pulse for an event, or nothing when it is silent or \p tuning turns it off.
std::optional<XrHapticPulse> HapticForEvent(XrPointerEvent event,
                                            const XrHapticTuning& tuning = {});

/*!
 * \brief Turns a ray's hit on a panel and a trigger value into hover, press and activation.
 *
 * Knows nothing about what the panel shows or does; any panel that can give its targets as
 * rectangles and the ray's hit in its pixels can use it.
 *
 * - A target is activated when the trigger is released on it, not when it goes down.
 * - The target is chosen from where the ray was a moment before the trigger crossed its level,
 *   since squeezing it moves the aim.
 * - Once pressed, the target keeps the ray through small drift. Drifting further than a share of
 *   its size cancels the press, which stays cancelled until the trigger is released.
 * - The hovered target is kept while the ray is just outside it, so edges do not flicker.
 * - The trigger belongs to the panel while the ray is on it, and until released when it went down
 *   there. A trigger already held when the ray arrives does not press.
 */
class CXrPanelPointer
{
public:
  XrPointerResult Update(const XrPointerInput& input);
  void Reset();

private:
  struct Sample
  {
    double time;
    std::optional<XrVector2f> hit;
  };

  int ResolveHover(const XrPointerInput& input) const;
  int ChoosePressTarget(const XrPointerInput& input, int hover) const;

  bool m_down{false};
  bool m_latched{false};
  int m_hover{-1};
  int m_pressed{-1};
  double m_lastHoverEvent{-1.0e9};
  std::deque<Sample> m_samples;
};

} // namespace KODI::WINDOWING::OPENXR

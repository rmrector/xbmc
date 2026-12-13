/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/XrPanelInteraction.h"

#include "windowing/openxr/overlays/XrPanelRay.h"

namespace KODI::WINDOWING::OPENXR
{

XrPanelInteractionResult CXrPanelInteraction::Update(const XrGamepadState& state,
                                                     const std::optional<XrPosef>& pointer,
                                                     const GuiQuad& quad,
                                                     XrExtent2Di size,
                                                     std::span<const XrRect2Di> targets,
                                                     double time,
                                                     const XrHapticSink& haptics,
                                                     const XrHapticTuning& tuning)
{
  const size_t hand = static_cast<size_t>(m_hand);

  XrPointerInput input;
  input.targets = targets;
  input.size = size;
  input.trigger = state.triggers[hand];
  input.time = time;
  if (const auto fraction = pointer ? IntersectQuadPlane(*pointer, quad) : std::nullopt)
    input.hit = XrVector2f{fraction->x * static_cast<float>(size.width),
                           fraction->y * static_cast<float>(size.height)};

  XrPanelInteractionResult result;
  result.pointer = m_pointer.Update(input);
  result.state = state;
  if (result.pointer.suppressTrigger)
    result.state.triggers[hand] = 0.0f;

  if (haptics)
  {
    if (const auto pulse = HapticForEvent(result.pointer.event, tuning))
      haptics(m_hand, *pulse);
  }
  return result;
}

} // namespace KODI::WINDOWING::OPENXR

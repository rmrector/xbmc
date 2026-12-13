/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/XrPanelPointer.h"

#include <algorithm>
#include <cmath>

namespace KODI::WINDOWING::OPENXR
{

namespace
{
constexpr float PRESS_LEVEL = 0.6f;
constexpr float RELEASE_LEVEL = 0.3f;

// Distances are shares of the target's smaller side, so they hold at any panel scale.
constexpr float HOVER_MARGIN = 0.15f;
constexpr float LOCK_SLOP = 0.75f;

// Where the ray was this long before the trigger crossed its level.
constexpr double REWIND_SECONDS = 0.05;
constexpr double SAMPLE_SECONDS = 0.25;
// Between two hover pulses, so crossing a column of targets feels like a texture, not a buzz.
constexpr double MIN_HOVER_EVENT_SECONDS = 0.05;

constexpr int64_t MS = 1'000'000;

float SmallerSide(const XrRect2Di& rect)
{
  return static_cast<float>(std::min(rect.extent.width, rect.extent.height));
}

//! Distance from a point to a rectangle; 0 inside.
float Distance(const XrVector2f& point, const XrRect2Di& rect)
{
  const float left = static_cast<float>(rect.offset.x);
  const float top = static_cast<float>(rect.offset.y);
  const float right = left + static_cast<float>(rect.extent.width);
  const float bottom = top + static_cast<float>(rect.extent.height);
  const float dx = std::max({left - point.x, 0.0f, point.x - right});
  const float dy = std::max({top - point.y, 0.0f, point.y - bottom});
  return std::hypot(dx, dy);
}

int TargetAt(std::span<const XrRect2Di> targets, const XrVector2f& point)
{
  for (size_t i = 0; i < targets.size(); ++i)
  {
    if (Distance(point, targets[i]) <= 0.0f &&
        point.x < static_cast<float>(targets[i].offset.x + targets[i].extent.width) &&
        point.y < static_cast<float>(targets[i].offset.y + targets[i].extent.height))
      return static_cast<int>(i);
  }
  return -1;
}

bool IsOnPanel(const XrPointerInput& input)
{
  return input.hit && input.hit->x >= 0.0f && input.hit->y >= 0.0f &&
         input.hit->x <= static_cast<float>(input.size.width) &&
         input.hit->y <= static_cast<float>(input.size.height);
}

XrVector2f Clamp(const XrVector2f& point, const XrRect2Di& rect)
{
  return {std::clamp(point.x, static_cast<float>(rect.offset.x),
                     static_cast<float>(rect.offset.x + rect.extent.width)),
          std::clamp(point.y, static_cast<float>(rect.offset.y),
                     static_cast<float>(rect.offset.y + rect.extent.height))};
}
} // namespace

std::optional<XrHapticPulse> HapticForEvent(XrPointerEvent event, const XrHapticTuning& tuning)
{
  XrHapticPulse pulse;
  switch (event)
  {
    case XrPointerEvent::HOVER_ENTER:
      if (!tuning.hover)
        return std::nullopt;
      pulse = {0.1f, 12 * MS};
      break;
    case XrPointerEvent::PRESS:
      pulse = {0.25f, 20 * MS};
      break;
    case XrPointerEvent::ACTIVATE:
      pulse = {0.5f, 30 * MS};
      break;
    case XrPointerEvent::CANCEL:
      pulse = {0.25f, 50 * MS};
      break;
    case XrPointerEvent::NONE:
      return std::nullopt;
  }

  if (tuning.intensity <= 0.0f || tuning.duration <= 0.0f)
    return std::nullopt;
  pulse.amplitude = std::min(pulse.amplitude * tuning.intensity, 1.0f);
  pulse.durationNs = static_cast<int64_t>(static_cast<double>(pulse.durationNs) *
                                    static_cast<double>(tuning.duration));
  return pulse;
}

int CXrPanelPointer::ResolveHover(const XrPointerInput& input) const
{
  if (!input.hit)
    return -1;

  if (m_hover >= 0)
  {
    const XrRect2Di& current = input.targets[static_cast<size_t>(m_hover)];
    if (Distance(*input.hit, current) <= HOVER_MARGIN * SmallerSide(current))
      return m_hover;
  }
  return TargetAt(input.targets, *input.hit);
}

int CXrPanelPointer::ChoosePressTarget(const XrPointerInput& input, int hover) const
{
  // A sample from before the squeeze, when it is on a target the ray is still close to.
  const double wanted = input.time - REWIND_SECONDS;
  for (auto it = m_samples.rbegin(); it != m_samples.rend(); ++it)
  {
    if (it->time > wanted)
      continue;
    if (!it->hit || !input.hit)
      break;

    const int earlier = TargetAt(input.targets, *it->hit);
    if (earlier >= 0)
    {
      const XrRect2Di& rect = input.targets[static_cast<size_t>(earlier)];
      if (Distance(*input.hit, rect) <= LOCK_SLOP * SmallerSide(rect))
        return earlier;
    }
    break;
  }
  return hover;
}

XrPointerResult CXrPanelPointer::Update(const XrPointerInput& input)
{
  const auto count = static_cast<int>(input.targets.size());
  if (m_hover >= count)
    m_hover = -1;
  if (m_pressed >= count)
    m_pressed = -1;

  m_samples.push_back({input.time, input.hit});
  while (m_samples.size() > 1 && input.time - m_samples.front().time > SAMPLE_SECONDS)
    m_samples.pop_front();

  const bool onPanel = IsOnPanel(input);
  const bool wasDown = m_down;
  m_down = wasDown ? input.trigger > RELEASE_LEVEL : input.trigger >= PRESS_LEVEL;
  const bool rose = m_down && !wasDown;

  XrPointerResult result;
  const int hover = ResolveHover(input);

  if (rose)
  {
    m_latched = onPanel;
    const int target = onPanel ? ChoosePressTarget(input, hover) : -1;
    if (target >= 0)
    {
      m_pressed = target;
      result.event = XrPointerEvent::PRESS;
    }
  }

  if (m_pressed >= 0 && result.event != XrPointerEvent::PRESS)
  {
    const XrRect2Di& rect = input.targets[static_cast<size_t>(m_pressed)];
    const bool drifted = !input.hit || Distance(*input.hit, rect) > LOCK_SLOP * SmallerSide(rect);
    if (drifted)
    {
      m_pressed = -1;
      result.event = XrPointerEvent::CANCEL;
    }
  }

  if (!m_down)
  {
    if (m_pressed >= 0)
    {
      result.activated = m_pressed;
      result.event = XrPointerEvent::ACTIVATE;
      m_pressed = -1;
    }
    m_latched = false;
  }

  if (result.event == XrPointerEvent::NONE && !m_down && hover >= 0 && hover != m_hover &&
      input.time - m_lastHoverEvent >= MIN_HOVER_EVENT_SECONDS)
  {
    result.event = XrPointerEvent::HOVER_ENTER;
    m_lastHoverEvent = input.time;
  }
  m_hover = hover;

  result.onPanel = onPanel;
  result.pressed = m_pressed;
  result.hover = m_pressed >= 0 ? m_pressed : hover;
  result.suppressTrigger = onPanel || m_latched;
  if (m_pressed >= 0)
    result.cursor = Clamp(*input.hit, input.targets[static_cast<size_t>(m_pressed)]);
  else if (onPanel)
    result.cursor = input.hit;
  return result;
}

void CXrPanelPointer::Reset()
{
  m_down = false;
  m_latched = false;
  m_hover = -1;
  m_pressed = -1;
  m_samples.clear();
}

} // namespace KODI::WINDOWING::OPENXR

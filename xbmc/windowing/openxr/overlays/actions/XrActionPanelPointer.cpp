/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/actions/XrActionPanelPointer.h"

namespace KODI::WINDOWING::OPENXR
{

namespace
{
constexpr float PRESS_LEVEL = 0.6f;
constexpr float RELEASE_LEVEL = 0.3f;
} // namespace

XrPanelPointerResult CXrActionPanelPointer::Update(bool onPanel, int button, float trigger)
{
  const bool wasDown = m_down;
  m_down = wasDown ? trigger > RELEASE_LEVEL : trigger >= PRESS_LEVEL;
  const bool risen = m_down && !wasDown;

  if (risen)
    m_latched = onPanel;
  else if (!m_down)
    m_latched = false;

  XrPanelPointerResult result;
  result.hover = onPanel ? button : -1;
  result.press = risen && onPanel && button >= 0;
  result.suppressTrigger = onPanel || m_latched;
  return result;
}

void CXrActionPanelPointer::Reset()
{
  m_down = false;
  m_latched = false;
}

} // namespace KODI::WINDOWING::OPENXR

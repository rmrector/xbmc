/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

namespace KODI::WINDOWING::OPENXR
{

struct XrPanelPointerResult
{
  //! The button under the ray, or -1.
  int hover{-1};
  //! The trigger went down on a button.
  bool press{false};
  //! The trigger must not reach the gamepad.
  bool suppressTrigger{false};
};

/*!
 * \brief Turns what the ray hits and the trigger value into a hover and a press.
 *
 * The trigger belongs to the panel while the ray is on it, and until released when it went down
 * there. A trigger already held when the ray arrives does not press.
 */
class CXrActionPanelPointer
{
public:
  /*!
   * \param onPanel The ray hits the panel, padding included.
   * \param button The button under the ray, or -1.
   * \param trigger The trigger value, 0..1.
   */
  XrPanelPointerResult Update(bool onPanel, int button, float trigger);
  void Reset();

private:
  bool m_down{false};
  bool m_latched{false};
};

} // namespace KODI::WINDOWING::OPENXR

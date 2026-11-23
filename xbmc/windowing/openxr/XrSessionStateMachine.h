/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <openxr/openxr.h>

namespace KODI::WINDOWING::OPENXR
{

/*! \brief What the owner of the session must do in response to an event. */
enum class XrSessionAction
{
  NONE,
  BEGIN,
  END,
  DESTROY,
};

/*!
 * \brief Tracks the OpenXR session lifecycle from runtime events.
 *
 * Performs no OpenXR calls. The owner executes the returned action and reports
 * whether the session is running through SetRunning().
 */
class CXrSessionStateMachine
{
public:
  XrSessionAction OnEvent(const XrEventDataBuffer& event);

  //! Call when a frame call reported XR_ERROR_SESSION_LOST.
  void OnSessionLost() { m_sessionLost = true; }
  //! Call when a frame call reported XR_ERROR_INSTANCE_LOST.
  void OnInstanceLost()
  {
    m_sessionLost = true;
    m_instanceLossPending = true;
  }
  void SetRunning(bool running) { m_running = running; }
  void Reset() { *this = CXrSessionStateMachine(); }

  XrSessionState GetState() const { return m_state; }
  bool IsRunning() const { return m_running; }
  bool IsVisible() const
  {
    return m_state == XR_SESSION_STATE_VISIBLE || m_state == XR_SESSION_STATE_FOCUSED;
  }
  bool IsFocused() const { return m_state == XR_SESSION_STATE_FOCUSED; }

  //! The session was lost and can be recreated on the same instance.
  bool IsSessionLost() const { return m_sessionLost; }
  //! The runtime asked the application to exit.
  bool IsExiting() const { return m_state == XR_SESSION_STATE_EXITING; }
  //! The instance will be lost; everything must be recreated from the instance.
  bool IsInstanceLossPending() const { return m_instanceLossPending; }

private:
  XrSessionState m_state{XR_SESSION_STATE_UNKNOWN};
  bool m_running{false};
  bool m_sessionLost{false};
  bool m_instanceLossPending{false};
};

} // namespace KODI::WINDOWING::OPENXR

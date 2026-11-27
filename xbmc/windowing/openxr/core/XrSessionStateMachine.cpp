/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/core/XrSessionStateMachine.h"

using namespace KODI::WINDOWING::OPENXR;

XrSessionAction CXrSessionStateMachine::OnEvent(const XrEventDataBuffer& event)
{
  switch (event.type)
  {
    case XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED:
    {
      const auto& changed = reinterpret_cast<const XrEventDataSessionStateChanged&>(event);
      m_state = changed.state;

      switch (m_state)
      {
        case XR_SESSION_STATE_READY:
          return XrSessionAction::BEGIN;
        case XR_SESSION_STATE_STOPPING:
          return XrSessionAction::END;
        case XR_SESSION_STATE_LOSS_PENDING:
          m_sessionLost = true;
          return XrSessionAction::DESTROY;
        case XR_SESSION_STATE_EXITING:
          return XrSessionAction::DESTROY;
        default:
          return XrSessionAction::NONE;
      }
    }
    case XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING:
      m_instanceLossPending = true;
      return XrSessionAction::DESTROY;
    default:
      return XrSessionAction::NONE;
  }
}

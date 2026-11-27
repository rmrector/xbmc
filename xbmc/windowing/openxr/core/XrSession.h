/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/core/IXrApi.h"
#include "windowing/openxr/core/XrFrameLoop.h"
#include "windowing/openxr/core/XrSessionStateMachine.h"

#include <functional>
#include <utility>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Owns an XrSession on an existing instance and drives its lifecycle.
 *
 * Swapchains created from the session must be destroyed before Destroy() runs.
 */
class CXrSession
{
public:
  CXrSession(IXrApi& api,
             XrInstance instance,
             XrViewConfigurationType viewConfiguration = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO);
  ~CXrSession() { Destroy(); }
  CXrSession(const CXrSession&) = delete;
  CXrSession& operator=(const CXrSession&) = delete;

  //! Creates the session. May be called again after the session was lost.
  XrResult Create(const XrSessionCreateInfo& createInfo);
  void Destroy();

  //! Called with every event, before the session reacts to it.
  using EventObserver = std::function<void(const XrEventDataBuffer&)>;
  void SetEventObserver(EventObserver observer) { m_observer = std::move(observer); }

  //! Drains the runtime event queue and begins or ends the session as requested.
  void ProcessEvents();

  /*!
   * \brief Runs one frame cycle.
   * \return XR_ERROR_SESSION_NOT_RUNNING when the session is not running.
   */
  XrResult RunFrame(XrEnvironmentBlendMode blendMode, const CXrFrameLoop::LayerBuilder& buildLayers);

  XrResult RequestExit();

  XrSession Get() const { return m_session; }
  bool IsCreated() const { return m_session != XR_NULL_HANDLE; }
  const CXrSessionStateMachine& GetState() const { return m_state; }
  const CXrFrameLoop& GetFrameLoop() const { return m_frameLoop; }

private:
  void OnFrameResult(XrResult result);

  IXrApi& m_api;
  XrInstance m_instance;
  XrViewConfigurationType m_viewConfiguration;
  XrSession m_session{XR_NULL_HANDLE};
  CXrSessionStateMachine m_state;
  CXrFrameLoop m_frameLoop;
  EventObserver m_observer;
};

} // namespace KODI::WINDOWING::OPENXR

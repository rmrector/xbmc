/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/core/XrSession.h"

using namespace KODI::WINDOWING::OPENXR;

CXrSession::CXrSession(IXrApi& api, XrInstance instance, XrViewConfigurationType viewConfiguration)
  : m_api(api), m_instance(instance), m_viewConfiguration(viewConfiguration)
{
}

XrResult CXrSession::Create(const XrSessionCreateInfo& createInfo)
{
  if (IsCreated())
    return XR_ERROR_CALL_ORDER_INVALID;

  m_state.Reset();
  return m_api.CreateSession(m_instance, &createInfo, &m_session);
}

void CXrSession::Destroy()
{
  if (!IsCreated())
    return;

  if (m_state.IsRunning() && !m_state.IsSessionLost())
    m_api.EndSession(m_session);

  m_api.DestroySession(m_session);
  m_session = XR_NULL_HANDLE;
  m_state.SetRunning(false);
}

void CXrSession::ProcessEvents()
{
  while (true)
  {
    XrEventDataBuffer event = XrStruct<XrEventDataBuffer>(XR_TYPE_EVENT_DATA_BUFFER);
    if (m_api.PollEvent(m_instance, &event) != XR_SUCCESS)
      return;

    if (m_observer)
      m_observer(event);

    switch (m_state.OnEvent(event))
    {
      case XrSessionAction::BEGIN:
      {
        XrSessionBeginInfo beginInfo = XrStruct<XrSessionBeginInfo>(XR_TYPE_SESSION_BEGIN_INFO);
        beginInfo.primaryViewConfigurationType = m_viewConfiguration;
        if (IsCreated() && XR_SUCCEEDED(m_api.BeginSession(m_session, &beginInfo)))
          m_state.SetRunning(true);
        break;
      }
      case XrSessionAction::END:
        if (IsCreated())
          m_api.EndSession(m_session);
        m_state.SetRunning(false);
        break;
      case XrSessionAction::DESTROY:
        m_state.SetRunning(false);
        Destroy();
        break;
      case XrSessionAction::NONE:
        break;
    }
  }
}

XrResult CXrSession::RunFrame(XrEnvironmentBlendMode blendMode,
                              const CXrFrameLoop::LayerBuilder& buildLayers)
{
  if (!IsCreated() || !m_state.IsRunning())
    return XR_ERROR_SESSION_NOT_RUNNING;

  const XrResult result = m_frameLoop.RunFrame(m_api, m_session, blendMode, buildLayers);
  OnFrameResult(result);
  return result;
}

XrResult CXrSession::RequestExit()
{
  if (!IsCreated())
    return XR_ERROR_HANDLE_INVALID;
  return m_api.RequestExitSession(m_session);
}

void CXrSession::OnFrameResult(XrResult result)
{
  if (result == XR_ERROR_SESSION_LOST)
  {
    m_state.OnSessionLost();
    Destroy();
  }
  else if (result == XR_ERROR_INSTANCE_LOST)
  {
    m_state.OnInstanceLost();
    Destroy();
  }
}

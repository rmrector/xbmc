/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/graphics/gl/XrGLGpuTimer.h"

#include "utils/log.h"

#include "system_gl.h"

namespace KODI::WINDOWING::OPENXR
{

#if defined(HAS_GL)

namespace
{
// Results arrive within a few frames; more queries than this mean they are not being collected.
constexpr size_t MAX_QUERIES = 8;
} // namespace

bool CXrGLGpuTimer::EnsureSupported()
{
  if (m_checked)
    return m_supported;

  m_checked = true;
  GLint bits = 0;
  // The error flag is cleared first so only this call's error is read.
  glGetError();
  glGetQueryiv(GL_TIME_ELAPSED, GL_QUERY_COUNTER_BITS, &bits);
  m_supported = glGetError() == GL_NO_ERROR && bits > 0;
  CLog::Log(LOGINFO, "OpenXR: GPU timer queries {} ({} bits)", m_supported ? "available" : "unavailable",
            bits);
  return m_supported;
}

void CXrGLGpuTimer::Release()
{
  if (m_active)
    glEndQuery(GL_TIME_ELAPSED);
  m_active = false;

  for (const unsigned int query : m_free)
    glDeleteQueries(1, &query);
  for (const unsigned int query : m_pending)
    glDeleteQueries(1, &query);
  if (m_current != 0)
    glDeleteQueries(1, &m_current);
  m_free.clear();
  m_pending.clear();
  m_current = 0;
  m_checked = false;
}

void CXrGLGpuTimer::BeginFrame()
{
  if (!EnsureSupported())
    return;

  // A frame that was never ended is closed here, so only one query is ever active.
  EndFrame();

  if (!m_free.empty())
  {
    m_current = m_free.back();
    m_free.pop_back();
  }
  else if (m_pending.size() < MAX_QUERIES)
  {
    glGenQueries(1, &m_current);
  }
  else
  {
    return;
  }

  glBeginQuery(GL_TIME_ELAPSED, m_current);
  m_active = true;
}

void CXrGLGpuTimer::EndFrame()
{
  if (!m_active)
    return;

  glEndQuery(GL_TIME_ELAPSED);
  m_pending.push_back(m_current);
  m_current = 0;
  m_active = false;
}

void CXrGLGpuTimer::TakeFinished(std::vector<float>& frameMs)
{
  while (!m_pending.empty())
  {
    const unsigned int query = m_pending.front();
    GLint available = 0;
    glGetQueryObjectiv(query, GL_QUERY_RESULT_AVAILABLE, &available);
    if (!available)
      break;

    GLuint64 nanoseconds = 0;
    glGetQueryObjectui64v(query, GL_QUERY_RESULT, &nanoseconds);
    frameMs.emplace_back(static_cast<float>(static_cast<double>(nanoseconds) / 1.0e6));
    m_free.push_back(query);
    m_pending.pop_front();
  }
}

#else

bool CXrGLGpuTimer::EnsureSupported()
{
  return false;
}

void CXrGLGpuTimer::Release() {}
void CXrGLGpuTimer::BeginFrame() {}
void CXrGLGpuTimer::EndFrame() {}
void CXrGLGpuTimer::TakeFinished(std::vector<float>&) {}

#endif

} // namespace KODI::WINDOWING::OPENXR

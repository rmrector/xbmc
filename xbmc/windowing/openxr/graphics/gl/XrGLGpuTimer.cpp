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

#if defined(HAS_GLES)
#include <EGL/egl.h>
#endif

#include <cstring>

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

#elif defined(HAS_GLES)

namespace
{
constexpr size_t MAX_QUERIES = 8;

constexpr unsigned int TIME_ELAPSED_EXT = 0x88BF;
constexpr unsigned int QUERY_COUNTER_BITS_EXT = 0x8864;
constexpr unsigned int QUERY_RESULT_AVAILABLE_EXT = 0x8867;
constexpr unsigned int QUERY_RESULT_EXT = 0x8866;
constexpr unsigned int GPU_DISJOINT_EXT = 0x8FBB;

// GL_EXT_disjoint_timer_query entry points, which the GLES headers may not declare.
struct TimerFunctions
{
  void (*genQueries)(GLsizei, GLuint*){nullptr};
  void (*deleteQueries)(GLsizei, const GLuint*){nullptr};
  void (*beginQuery)(GLenum, GLuint){nullptr};
  void (*endQuery)(GLenum){nullptr};
  void (*getQueryiv)(GLenum, GLenum, GLint*){nullptr};
  void (*getQueryObjectuiv)(GLuint, GLenum, GLuint*){nullptr};
  void (*getQueryObjectui64v)(GLuint, GLenum, GLuint64*){nullptr};
};
TimerFunctions g_gl;

template<typename Fn>
void Load(Fn& fn, const char* name)
{
  fn = reinterpret_cast<Fn>(eglGetProcAddress(name));
}
} // namespace

bool CXrGLGpuTimer::EnsureSupported()
{
  if (m_checked)
    return m_supported;

  m_checked = true;
  const char* extensions = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
  if (extensions && std::strstr(extensions, "GL_EXT_disjoint_timer_query") != nullptr)
  {
    Load(g_gl.genQueries, "glGenQueriesEXT");
    Load(g_gl.deleteQueries, "glDeleteQueriesEXT");
    Load(g_gl.beginQuery, "glBeginQueryEXT");
    Load(g_gl.endQuery, "glEndQueryEXT");
    Load(g_gl.getQueryiv, "glGetQueryivEXT");
    Load(g_gl.getQueryObjectuiv, "glGetQueryObjectuivEXT");
    Load(g_gl.getQueryObjectui64v, "glGetQueryObjectui64vEXT");
  }

  GLint bits = 0;
  if (g_gl.genQueries && g_gl.deleteQueries && g_gl.beginQuery && g_gl.endQuery &&
      g_gl.getQueryiv && g_gl.getQueryObjectuiv && g_gl.getQueryObjectui64v)
  {
    g_gl.getQueryiv(TIME_ELAPSED_EXT, QUERY_COUNTER_BITS_EXT, &bits);
  }
  m_supported = bits > 0;
  CLog::Log(LOGINFO, "OpenXR: GPU timer queries {} ({} bits)", m_supported ? "available" : "unavailable",
            bits);
  return m_supported;
}

void CXrGLGpuTimer::Release()
{
  if (m_supported)
  {
    if (m_active)
      g_gl.endQuery(TIME_ELAPSED_EXT);
    for (const unsigned int query : m_free)
      g_gl.deleteQueries(1, &query);
    for (const unsigned int query : m_pending)
      g_gl.deleteQueries(1, &query);
    if (m_current != 0)
      g_gl.deleteQueries(1, &m_current);
  }
  m_active = false;
  m_free.clear();
  m_pending.clear();
  m_current = 0;
  m_checked = false;
  m_supported = false;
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
    g_gl.genQueries(1, &m_current);
  }
  else
  {
    return;
  }

  g_gl.beginQuery(TIME_ELAPSED_EXT, m_current);
  m_active = true;
}

void CXrGLGpuTimer::EndFrame()
{
  if (!m_active)
    return;

  g_gl.endQuery(TIME_ELAPSED_EXT);
  m_pending.push_back(m_current);
  m_current = 0;
  m_active = false;
}

void CXrGLGpuTimer::TakeFinished(std::vector<float>& frameMs)
{
  if (!m_supported)
    return;

  while (!m_pending.empty())
  {
    const unsigned int query = m_pending.front();
    GLuint available = 0;
    g_gl.getQueryObjectuiv(query, QUERY_RESULT_AVAILABLE_EXT, &available);
    if (!available)
      break;

    GLuint64 nanoseconds = 0;
    g_gl.getQueryObjectui64v(query, QUERY_RESULT_EXT, &nanoseconds);
    // Reading the flag also clears it; a disjoint result (clock change, context reset) is dropped.
    GLint disjoint = 0;
    glGetIntegerv(GPU_DISJOINT_EXT, &disjoint);
    if (!disjoint)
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

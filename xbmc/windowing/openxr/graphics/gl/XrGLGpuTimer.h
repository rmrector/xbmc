/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/timing/XrGpuTimer.h"

#include <deque>
#include <vector>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Times a frame with one time elapsed query around all its commands.
 *
 * Uses GL_TIME_ELAPSED on desktop GL and GL_EXT_disjoint_timer_query on OpenGL ES.
 *
 * The query spans from the start of the frame's rendering to the end of its commands, so time the
 * GPU waits for commands to be recorded counts too: with a CPU bound frame it reads high. All
 * calls need the GL context to be current. Does nothing without timer queries.
 */
class CXrGLGpuTimer : public IXrGpuTimer
{
public:
  ~CXrGLGpuTimer() override = default;

  //! Deletes the queries; the context must be current.
  void Release();

  void BeginFrame() override;
  void EndFrame() override;
  void TakeFinished(std::vector<float>& frameMs) override;

private:
  bool EnsureSupported();

  bool m_checked{false};
  bool m_supported{false};
  bool m_active{false};
  unsigned int m_current{0};
  std::vector<unsigned int> m_free;
  std::deque<unsigned int> m_pending;
};

} // namespace KODI::WINDOWING::OPENXR

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrIdleFrameGate.h"

namespace KODI::WINDOWING::OPENXR
{

bool CXrIdleFrameGate::ShouldSkip(const XrFrameDemand& demand, Clock::time_point now) const
{
  if (!m_valid || demand.guiDirty || demand.videoFrameDue || demand.overlayDue)
    return false;

  return now - m_lastDrawn < MAX_IDLE;
}

void CXrIdleFrameGate::OnDrawn(Clock::time_point now)
{
  m_valid = true;
  m_lastDrawn = now;
}

} // namespace KODI::WINDOWING::OPENXR

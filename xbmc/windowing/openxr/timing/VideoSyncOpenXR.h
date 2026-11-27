/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/VideoSync.h"
#include "windowing/openxr/timing/XrFrameClock.h"

#include <memory>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Video reference clock that ticks with the frames of the headset's compositor.
 */
class CVideoSyncOpenXR : public CVideoSync
{
public:
  CVideoSyncOpenXR(CVideoReferenceClock* clock, std::shared_ptr<CXrFrameTimer> timer);

  bool Setup() override;
  void Run(CEvent& stopEvent) override;
  void Cleanup() override;
  float GetFps() override;

private:
  std::shared_ptr<CXrFrameTimer> m_timer;
};

} // namespace KODI::WINDOWING::OPENXR

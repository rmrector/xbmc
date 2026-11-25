/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <string>

#include <openxr/openxr.h>

namespace KODI::WINDOWING::OPENXR
{

struct XrDebugStats
{
  //! 0 when unknown.
  float refreshRate{0.0f};
  //! Negative when unknown.
  float latencyMs{-1.0f};
  float ipdMm{0.0f};
  XrSessionState sessionState{XR_SESSION_STATE_UNKNOWN};
  int guiWidth{0};
  int guiHeight{0};
  //! Layers that were drawn in the last submitted frame.
  int layers{0};
};

const char* GetSessionStateName(XrSessionState state);

//! The realtime headset line of the debug overlays.
std::string FormatHeadsetDebugLine(const XrDebugStats& stats);

//! The line describing what is rendered for the headset.
std::string FormatLayerDebugLine(const XrDebugStats& stats);

} // namespace KODI::WINDOWING::OPENXR

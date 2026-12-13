/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/input/XrInputBindings.h"

#include <cstddef>
#include <cstdint>
#include <functional>

namespace KODI::WINDOWING::OPENXR
{

//! Values match XR_GAMEPAD_LEFT and XR_GAMEPAD_RIGHT.
enum class XrHand : size_t
{
  LEFT = XR_GAMEPAD_LEFT,
  RIGHT = XR_GAMEPAD_RIGHT,
};

struct XrHapticPulse
{
  //! 0..1.
  float amplitude{0.0f};
  int64_t durationNs{0};
};

//! The user's scaling of the pulses of pointing at panels.
struct XrHapticTuning
{
  //! Multiplies amplitudes; 0 turns haptics off.
  float intensity{1.0f};
  //! Multiplies durations.
  float duration{1.0f};
  //! Whether moving onto a target pulses.
  bool hover{true};
};

//! Plays a pulse on a controller. May be called from the render thread.
using XrHapticSink = std::function<void(XrHand, const XrHapticPulse&)>;

} // namespace KODI::WINDOWING::OPENXR

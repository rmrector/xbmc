/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <chrono>

namespace KODI::WINDOWING::OPENXR
{

//! What would make the next frame differ from the last one that was drawn.
struct XrFrameDemand
{
  //! A control of the GUI changed.
  bool guiDirty{false};
  //! A new video picture, or a debug overlay of the player, is due.
  bool videoFrameDue{false};
  //! An overlay of the backend is due for a redraw or has to be released.
  bool overlayDue{false};
};

/*!
 * \brief Decides whether a frame can be presented again without drawing it.
 *
 * The layers keep their last image, so while nothing changed the frame loop only has to
 * resubmit them. A frame is drawn at least every MAX_IDLE as a safety net for changes that do
 * not mark the GUI dirty, such as settings read while drawing.
 */
class CXrIdleFrameGate
{
public:
  using Clock = std::chrono::steady_clock;

  static constexpr std::chrono::milliseconds MAX_IDLE{500};

  //! True when the last drawn images are still current for this frame.
  bool ShouldSkip(const XrFrameDemand& demand, Clock::time_point now) const;

  //! A frame was drawn into the images of the layers.
  void OnDrawn(Clock::time_point now);

  //! The images no longer match what is shown, e.g. the session was lost or is not running.
  void Invalidate() { m_valid = false; }

private:
  bool m_valid{false};
  Clock::time_point m_lastDrawn{};
};

} // namespace KODI::WINDOWING::OPENXR

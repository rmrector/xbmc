/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "threads/Event.h"
#include "windowing/openxr/timing/XrRateMeter.h"

#include <cstdint>
#include <mutex>

#include <openxr/openxr.h>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Turns the predicted display times of successive frames into vblank counts.
 *
 * One vblank is one display period. Frames Kodi did not submit show up as extra vblanks.
 */
class CXrFrameClock
{
public:
  //! Longest gap reported in one step; a longer stall is not worth more precision.
  static constexpr int MAX_VBLANKS = 1000;

  /*!
   * \brief Registers the next frame.
   * \return Vblanks since the previous frame; 0 for the first frame, for a time that did not
   *         advance and for an unknown period.
   */
  int OnFrame(XrTime displayTime, XrDuration period);

  //! Refresh rate of the last frame's period, or 0 when unknown.
  float GetFps() const;

  void Reset() { *this = CXrFrameClock(); }

private:
  XrTime m_lastTime{0};
  XrDuration m_period{0};
  bool m_hasLast{false};
};

/*!
 * \brief Timing of one submitted frame.
 */
struct XrFrameSample
{
  XrTime displayTime{0};
  XrDuration period{0};
  //! Host counter when the runtime released the frame.
  int64_t hostTime{0};
  //! Time from release to display beyond the one period Kodi's clock already accounts for, in
  //! milliseconds; negative when unknown.
  float latencyMs{-1.0f};
};

/*!
 * \brief Hands frame timing from the thread that submits frames to the video reference clock.
 */
class CXrFrameTimer
{
public:
  void Publish(const XrFrameSample& sample);

  /*!
   * \brief Takes the vblanks counted since the last call.
   * \return False when no vblank has happened.
   */
  bool Take(int& vblanks, int64_t& hostTime);

  //! Signaled by Publish().
  CEvent& GetEvent() { return m_event; }
  //! Refresh rate of the headset, or 0 until a frame was published.
  float GetFps() const;
  //! Smoothed display latency in milliseconds, or a negative value when unknown.
  float GetLatencyMs() const;
  //! Tells whether the frames published from now on were drawn by Kodi or resubmitted.
  void SetFrameDrawn(bool drawn);
  //! Latency smoothed over drawn frames only, or a negative value when unknown.
  float GetDrawnLatencyMs() const;
  //! Latency smoothed over resubmitted frames only, or a negative value when unknown.
  float GetIdleLatencyMs() const;
  //! Frames handed over per second and the time between their display times.
  XrRateStats GetFrameStats() const;
  //! Display periods without a frame since the first one.
  int64_t GetMissedFrames() const;

private:
  mutable std::mutex m_mutex;
  CXrFrameClock m_clock;
  CXrRateMeter m_meter;
  int64_t m_missed{0};
  CEvent m_event;
  int m_vblanks{0};
  int64_t m_hostTime{0};
  float m_latencyMs{-1.0f};
  float m_drawnLatencyMs{-1.0f};
  float m_idleLatencyMs{-1.0f};
  bool m_frameDrawn{false};
};

} // namespace KODI::WINDOWING::OPENXR

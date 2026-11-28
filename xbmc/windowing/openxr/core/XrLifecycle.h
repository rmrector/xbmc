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

enum class XrPauseAction
{
  NONE,
  PAUSE,
  RESUME,
};

/*!
 * \brief Pauses playback when the picture stops being visible, e.g. the headset was removed, and
 *        resumes it when the picture returns, but only if this paused it.
 */
class CXrAutoPause
{
public:
  /*!
   * \param visible The session is visible or focused.
   * \param playing Video is playing and not paused.
   * \param paused Video is paused.
   */
  XrPauseAction Update(bool visible, bool playing, bool paused);

private:
  bool m_wasVisible{true};
  bool m_pausedByUs{false};
};

/*!
 * \brief Decides when to close the runtime's dashboard while it covers the app at launch.
 *
 * The session state does not tell whether the dashboard is open, so closing is asked a few times,
 * spaced apart, from the first moment the session is visible.
 */
class CXrDashboardCloser
{
public:
  using Clock = std::chrono::steady_clock;

  static constexpr int MAX_CLOSES = 3;
  static constexpr std::chrono::milliseconds INTERVAL{2000};

  //! True when the dashboard should be closed now.
  bool Update(bool visible, Clock::time_point now);

private:
  int m_closes{0};
  Clock::time_point m_lastClose{};
};

/*!
 * \brief Decides when to try again after a session or instance was lost.
 *
 * Attempts are spaced by a delay that doubles after every failure up to a limit; the policy
 * gives up after a number of consecutive failures.
 */
class CXrRecoveryPolicy
{
public:
  using Clock = std::chrono::steady_clock;

  static constexpr std::chrono::milliseconds FIRST_DELAY{1000};
  static constexpr std::chrono::milliseconds MAX_DELAY{16000};
  static constexpr int MAX_FAILURES = 10;

  //! True when an attempt is due. Never true after giving up.
  bool ShouldAttempt(Clock::time_point now) const;
  //! Registers an attempt made at \p now.
  void OnAttempt(Clock::time_point now, bool success);
  //! Starts over, e.g. after the session was lost again.
  void Reset() { *this = CXrRecoveryPolicy(); }

  bool GaveUp() const { return m_failures >= MAX_FAILURES; }

private:
  int m_failures{0};
  bool m_hasAttempt{false};
  Clock::time_point m_lastAttempt{};
};

} // namespace KODI::WINDOWING::OPENXR

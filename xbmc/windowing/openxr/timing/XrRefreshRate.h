/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <optional>
#include <vector>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief The lowest display rate that shows each picture of the content a whole number of times.
 *
 * Rates within 0.5% of a multiple count, so 23.976 fps matches 72 Hz. When there is none, the
 * rate whose pictures are held closest to their time (a whole number of refreshes), the lowest
 * on a tie, so 50 fps gets 96 Hz from 72 to 144 Hz.
 * \param contentFps Frames per second of the video.
 * \param supported Rates the headset offers, in Hz, in any order.
 * \return The rate, or 0 when there is no video frame rate or no rate to choose from.
 */
float ChooseDisplayRefreshRate(float contentFps, const std::vector<float>& supported);

//! The supported rate nearest to \p wanted, the lowest on a tie; \p wanted when there are none.
float NearestSupportedRate(float wanted, const std::vector<float>& supported);

/*!
 * \brief Decides when the display rate is requested, so it is asked for once per change.
 *
 * Starts in the runtime's default rate.
 */
class CXrRefreshRatePolicy
{
public:
  /*!
   * \param contentFps Frames per second of the video shown full screen, 0 when there is none.
   * \param restoreWhenIdle Go back to the default rate once there is no video.
   * \param supported Rates the headset offers.
   * \param idleRate Rate used with no video, at the start, and for video no rate matches; 0 for
   *        the runtime's default.
   * \return The rate to request, 0 for the default, if it differs from the last one requested.
   */
  std::optional<float> Update(float contentFps,
                              bool restoreWhenIdle,
                              const std::vector<float>& supported,
                              float idleRate = 0.0f);

  //! The session was created again and runs at the default rate.
  void Reset() { m_requested = 0.0f; }

private:
  float m_requested{0.0f};
};

} // namespace KODI::WINDOWING::OPENXR

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <cstdint>

namespace KODI::WINDOWING::OPENXR
{

//! Events per second and a duration they carried, over one measuring window.
struct XrRateStats
{
  float rate{0.0f};
  float averageMs{0.0f};
  float maxMs{0.0f};
};

/*!
 * \brief Measures how often something happens and how long each occurrence took.
 *
 * Results are published once per window; the previous window's results are kept until the next
 * one closes, or reported as zero when nothing happened for two windows.
 */
class CXrRateMeter
{
public:
  static constexpr int64_t WINDOW_NS = 1'000'000'000;

  //! Registers an event at time \p nowNs (any steady clock) that took \p valueMs.
  void Add(int64_t nowNs, float valueMs);

  XrRateStats Get(int64_t nowNs) const;

private:
  bool m_started{false};
  int64_t m_windowStart{0};
  int64_t m_lastEvent{0};
  int m_count{0};
  double m_sumMs{0.0};
  float m_maxMs{0.0f};
  XrRateStats m_published;
};

} // namespace KODI::WINDOWING::OPENXR

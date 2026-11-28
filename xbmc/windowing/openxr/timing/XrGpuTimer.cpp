/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/timing/XrGpuTimer.h"

namespace KODI::WINDOWING::OPENXR
{

void CXrGpuFrameSums::Add(uint64_t frame, float ms)
{
  m_sums[frame] += ms;
}

std::vector<float> CXrGpuFrameSums::Take(uint64_t completeBefore)
{
  std::vector<float> frames;
  const auto end = m_sums.lower_bound(completeBefore);
  for (auto it = m_sums.begin(); it != end; ++it)
    frames.emplace_back(it->second);
  m_sums.erase(m_sums.begin(), end);
  return frames;
}

} // namespace KODI::WINDOWING::OPENXR

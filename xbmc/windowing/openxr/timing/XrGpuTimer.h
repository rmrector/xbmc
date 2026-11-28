/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <cstdint>
#include <map>
#include <vector>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Measures how long the GPU takes for the commands of each frame.
 *
 * Results arrive some frames after the commands were issued; TakeFinished() hands over those that
 * are ready. Everything is called from the render thread.
 */
class IXrGpuTimer
{
public:
  virtual ~IXrGpuTimer() = default;

  //! The frame's rendering starts.
  virtual void BeginFrame() = 0;
  //! All commands of the frame have been issued.
  virtual void EndFrame() = 0;
  //! Appends the GPU time in milliseconds of the frames whose results are ready, oldest first.
  virtual void TakeFinished(std::vector<float>& frameMs) = 0;
};

/*!
 * \brief Adds up the spans of a frame whose results arrive one by one, in frame order.
 *
 * A frame can be measured in several spans, e.g. one per executed command list.
 */
class CXrGpuFrameSums
{
public:
  //! Adds a span of \p ms to \p frame. Frames never decrease.
  void Add(uint64_t frame, float ms);

  //! Removes and returns the sums of the frames before \p completeBefore, oldest first.
  std::vector<float> Take(uint64_t completeBefore);

private:
  std::map<uint64_t, float> m_sums;
};

} // namespace KODI::WINDOWING::OPENXR

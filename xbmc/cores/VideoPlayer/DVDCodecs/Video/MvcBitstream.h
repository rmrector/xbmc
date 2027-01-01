/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace MVC
{
struct Configuration
{
  //! Length prefix size of the NAL units in packets, 0 for Annex B.
  int nalLengthSize{0};
  //! Base view parameter sets followed by those of the mvcC box.
  std::vector<std::vector<uint8_t>> parameterSets;
};

/*!
 * \brief Parse H.264 extradata of an MVC stream: an avcC record followed by
 * an mvcC box, as kept by Matroska and MP4.
 * \return nothing when the extradata has no usable mvcC box
 */
std::optional<Configuration> ParseConfiguration(std::span<const uint8_t> extradata);

/*!
 * \brief Split a packet into NAL units without start codes or length prefixes.
 * \param nalLengthSize length prefix size, 0 for Annex B
 */
std::vector<std::span<const uint8_t>> SplitNalUnits(std::span<const uint8_t> data,
                                                    int nalLengthSize);

//! NAL units that edge264-mvc cannot use (unspecified types), seen on some 3D Blu-rays.
bool IsIgnoredNalUnit(std::span<const uint8_t> nal);
} // namespace MVC

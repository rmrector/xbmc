/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "MvcBitstream.h"

#include <algorithm>
#include <array>

namespace MVC
{
namespace
{
// Reads count units with 16-bit lengths from the front of rest.
bool TakeUnits(std::span<const uint8_t>& rest,
               unsigned count,
               std::vector<std::vector<uint8_t>>& out)
{
  for (unsigned i = 0; i < count; ++i)
  {
    if (rest.size() < 2)
      return false;
    const size_t len = static_cast<size_t>(rest[0]) << 8 | rest[1];
    if (rest.size() < 2 + len)
      return false;
    out.emplace_back(rest.begin() + 2, rest.begin() + 2 + len);
    rest = rest.subspan(2 + len);
  }
  return true;
}

// Parameter sets of an avcC-like record; spsMask is 0x1f for avcC, 0x7f for mvcC.
std::optional<int> RecordParameterSets(std::span<const uint8_t> record,
                                       uint8_t spsMask,
                                       std::vector<std::vector<uint8_t>>& out)
{
  if (record.size() < 7 || record[0] != 1)
    return std::nullopt;
  const int lengthSize = (record[4] & 3) + 1;
  std::span<const uint8_t> rest = record.subspan(6);
  if (!TakeUnits(rest, record[5] & spsMask, out) || rest.empty())
    return std::nullopt;
  const unsigned ppsCount = rest[0];
  rest = rest.subspan(1);
  if (!TakeUnits(rest, ppsCount, out))
    return std::nullopt;
  return lengthSize;
}
} // namespace

std::optional<Configuration> ParseConfiguration(std::span<const uint8_t> extradata)
{
  Configuration config;
  const auto lengthSize = RecordParameterSets(extradata, 0x1f, config.parameterSets);
  if (!lengthSize)
    return std::nullopt;
  config.nalLengthSize = *lengthSize;

  constexpr std::array<uint8_t, 4> tag{'m', 'v', 'c', 'C'};
  for (size_t i = 8; i + 4 <= extradata.size(); ++i)
  {
    if (!std::equal(tag.begin(), tag.end(), extradata.begin() + i))
      continue;
    // The box size is not used: MakeMKV writes it without counting its own 4 bytes.
    if (!RecordParameterSets(extradata.subspan(i + 4), 0x7f, config.parameterSets))
      return std::nullopt;
    return config;
  }
  return std::nullopt;
}

std::vector<std::span<const uint8_t>> SplitNalUnits(std::span<const uint8_t> data,
                                                    int nalLengthSize)
{
  std::vector<std::span<const uint8_t>> nals;

  if (nalLengthSize > 0)
  {
    while (data.size() >= static_cast<size_t>(nalLengthSize))
    {
      size_t len = 0;
      for (int i = 0; i < nalLengthSize; ++i)
        len = len << 8 | data[i];
      data = data.subspan(nalLengthSize);
      if (len == 0 || len > data.size())
        break;
      nals.push_back(data.first(len));
      data = data.subspan(len);
    }
    return nals;
  }

  // Annex B: a NAL unit runs up to the next 00 00 01, minus trailing zeros.
  auto startCode = [&](size_t from) -> size_t
  {
    for (size_t i = from; i + 3 <= data.size(); ++i)
      if (data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 1)
        return i;
    return data.size();
  };

  size_t pos = startCode(0);
  while (pos < data.size())
  {
    const size_t begin = pos + 3;
    const size_t next = startCode(begin);
    size_t end = next;
    while (end > begin && data[end - 1] == 0)
      --end;
    if (end > begin)
      nals.push_back(data.subspan(begin, end - begin));
    pos = next;
  }
  return nals;
}

bool IsIgnoredNalUnit(std::span<const uint8_t> nal)
{
  if (nal.empty())
    return true;
  const unsigned type = nal[0] & 0x1f;
  return type == 0 || type >= 24;
}
} // namespace MVC

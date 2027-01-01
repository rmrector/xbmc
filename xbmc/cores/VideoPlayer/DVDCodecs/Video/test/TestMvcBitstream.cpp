/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "cores/VideoPlayer/DVDCodecs/Video/MvcBitstream.h"

#include <vector>

#include <gtest/gtest.h>

using namespace MVC;

namespace
{
using Bytes = std::vector<uint8_t>;

// avcC record: one SPS {0x67, 0x42}, one PPS {0x68}, 4 byte lengths.
Bytes AvcC()
{
  return {1, 0x64, 0, 0x28, 0xFF, 0xE1, 0, 2, 0x67, 0x42, 1, 0, 1, 0x68};
}

// mvcC box with one subset SPS {0x6F, 0x01, 0x02} and one PPS {0x68}.
Bytes MvcC()
{
  Bytes b{0, 0, 0, 0, 'm', 'v', 'c', 'C', 1, 0x80, 0, 0x28, 0xFF, 0x81, 0, 3, 0x6F, 1, 2, 1, 0, 1, 0x68};
  b[3] = static_cast<uint8_t>(b.size());
  return b;
}
} // namespace

TEST(TestMvcBitstream, ParsesAvcCFollowedByMvcC)
{
  Bytes data = AvcC();
  const Bytes mvc = MvcC();
  data.insert(data.end(), mvc.begin(), mvc.end());

  const auto config = ParseConfiguration(data);
  ASSERT_TRUE(config);
  EXPECT_EQ(config->nalLengthSize, 4);
  ASSERT_EQ(config->parameterSets.size(), 4u);
  EXPECT_EQ(config->parameterSets[0], (Bytes{0x67, 0x42}));
  EXPECT_EQ(config->parameterSets[1], Bytes{0x68});
  EXPECT_EQ(config->parameterSets[2], (Bytes{0x6F, 1, 2}));
  EXPECT_EQ(config->parameterSets[3], Bytes{0x68});
}

TEST(TestMvcBitstream, AcceptsMvcCSizeNotCountingItself)
{
  Bytes data = AvcC();
  Bytes mvc = MvcC();
  mvc[3] -= 4;
  data.insert(data.end(), mvc.begin(), mvc.end());
  const auto config = ParseConfiguration(data);
  ASSERT_TRUE(config);
  EXPECT_EQ(config->parameterSets.size(), 4u);
}

TEST(TestMvcBitstream, RejectsPlainAvcC)
{
  EXPECT_FALSE(ParseConfiguration(AvcC()));
}

TEST(TestMvcBitstream, RejectsTruncatedMvcC)
{
  Bytes data = AvcC();
  Bytes mvc = MvcC();
  mvc.pop_back();
  data.insert(data.end(), mvc.begin(), mvc.end());
  EXPECT_FALSE(ParseConfiguration(data));
}

TEST(TestMvcBitstream, SplitsLengthPrefixedNalUnits)
{
  const Bytes data{0, 0, 0, 2, 0x65, 0xAA, 0, 0, 0, 1, 0x41};
  const auto nals = SplitNalUnits(data, 4);
  ASSERT_EQ(nals.size(), 2u);
  EXPECT_EQ(Bytes(nals[0].begin(), nals[0].end()), (Bytes{0x65, 0xAA}));
  EXPECT_EQ(Bytes(nals[1].begin(), nals[1].end()), Bytes{0x41});
}

TEST(TestMvcBitstream, SplitsTwoByteLengths)
{
  const Bytes data{0, 1, 0x41, 0, 2, 0x65, 0xAA};
  EXPECT_EQ(SplitNalUnits(data, 2).size(), 2u);
}

TEST(TestMvcBitstream, StopsAtOverlongLength)
{
  const Bytes data{0, 0, 0, 1, 0x41, 0, 0, 0, 9, 0x65};
  EXPECT_EQ(SplitNalUnits(data, 4).size(), 1u);
}

TEST(TestMvcBitstream, SplitsAnnexBWithMixedStartCodes)
{
  const Bytes data{0, 0, 0, 1, 0x67, 0x42, 0, 0, 1, 0x68, 0, 0, 0, 1, 0x65, 0xAA, 0xBB};
  const auto nals = SplitNalUnits(data, 0);
  ASSERT_EQ(nals.size(), 3u);
  EXPECT_EQ(Bytes(nals[0].begin(), nals[0].end()), (Bytes{0x67, 0x42}));
  EXPECT_EQ(Bytes(nals[1].begin(), nals[1].end()), Bytes{0x68});
  EXPECT_EQ(Bytes(nals[2].begin(), nals[2].end()), (Bytes{0x65, 0xAA, 0xBB}));
}

TEST(TestMvcBitstream, IgnoresUnspecifiedNalTypes)
{
  EXPECT_TRUE(IsIgnoredNalUnit(Bytes{0x00}));
  EXPECT_TRUE(IsIgnoredNalUnit(Bytes{0x18}));
  EXPECT_TRUE(IsIgnoredNalUnit(Bytes{0x1F}));
  EXPECT_FALSE(IsIgnoredNalUnit(Bytes{0x14}));
  EXPECT_FALSE(IsIgnoredNalUnit(Bytes{0x6F}));
}

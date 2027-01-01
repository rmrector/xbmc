/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "DVDVideoCodec.h"
#include "cores/VideoPlayer/DVDStreamInfo.h"

#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <span>

#include "Edge264MvcApi.h"

class CVideoBufferPoolSysMem;

/*!
 * \brief Software decoder for H.264 MVC (3D Blu-ray) using edge264-mvc.
 *
 * Both views are packed into one double-wide frame, left view on the left,
 * and reported as side-by-side stereo.
 */
class CDVDVideoCodecEdge264MVC : public CDVDVideoCodec
{
public:
  explicit CDVDVideoCodecEdge264MVC(CProcessInfo& processInfo);
  ~CDVDVideoCodecEdge264MVC() override;

  //! Whether the stream carries an MVC configuration this decoder can use.
  static bool Supports(const CDVDStreamInfo& hints);

  bool Open(CDVDStreamInfo& hints, CDVDCodecOptions& options) override;
  bool AddData(const DemuxPacket& packet) override;
  void Reset() override;
  VCReturn GetPicture(VideoPicture* pVideoPicture) override;
  const char* GetName() override { return "edge264-mvc"; }
  void SetCodecControl(int flags) override { m_codecControlFlags = flags; }

private:
  struct PacketTimes
  {
    double pts;
    double dts;
    double duration;
  };

  bool SendNal(std::span<const uint8_t> nal, int64_t serial);
  void ReceiveFrames();
  void ReleaseFrames();

  const Edge264MvcApi* m_api{Edge264MvcApi::Get()};
  Edge264MvcDecoder* m_decoder{nullptr};
  CDVDStreamInfo m_hints;
  int m_nalLengthSize{0};
  int m_codecControlFlags{0};
  bool m_ended{false};
  int m_width{0};
  int m_height{0};

  int64_t m_serial{0};
  std::map<int64_t, PacketTimes> m_times;
  std::deque<Edge264MvcFrame> m_frames;
  std::shared_ptr<CVideoBufferPoolSysMem> m_pool;
};

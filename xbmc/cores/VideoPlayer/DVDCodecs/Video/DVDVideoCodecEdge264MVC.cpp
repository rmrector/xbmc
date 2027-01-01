/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "DVDVideoCodecEdge264MVC.h"

#include "MvcBitstream.h"
#include "cores/VideoPlayer/DVDCodecs/DVDCodecs.h"
#include "cores/VideoPlayer/Buffers/VideoBuffer.h"
#include "cores/VideoPlayer/Interface/DemuxPacket.h"
#include "cores/VideoPlayer/Interface/TimingConstants.h"
#include "utils/log.h"

#include <algorithm>
#include <cstring>
#include <thread>

namespace
{
constexpr size_t MAX_TRACKED_PACKETS = 256;
constexpr int STRIDE_ALIGN = 32;

int AlignUp(int value, int align)
{
  return (value + align - 1) / align * align;
}

void CopyPlane(uint8_t* dst, int dstStride, const uint8_t* src, int srcStride, int width, int rows)
{
  for (int y = 0; y < rows; ++y)
    std::memcpy(dst + static_cast<size_t>(y) * dstStride, src + static_cast<size_t>(y) * srcStride,
                width);
}
} // namespace

CDVDVideoCodecEdge264MVC::CDVDVideoCodecEdge264MVC(CProcessInfo& processInfo)
  : CDVDVideoCodec(processInfo)
{
}

CDVDVideoCodecEdge264MVC::~CDVDVideoCodecEdge264MVC()
{
  ReleaseFrames();
  if (m_decoder)
    m_api->close(&m_decoder);
}

bool CDVDVideoCodecEdge264MVC::Supports(const CDVDStreamInfo& hints)
{
  if (hints.codec != AV_CODEC_ID_H264)
    return false;
  if (!Edge264MvcApi::Get())
  {
    CLog::LogF(LOGDEBUG, "edge264-mvc library not available");
    return false;
  }
  if (!hints.extradata || hints.bitdepth > 8)
    return false;
  const bool hasMvc =
      MVC::ParseConfiguration({hints.extradata.GetData(), hints.extradata.GetSize()}).has_value();
  CLog::LogF(LOGDEBUG, "extradata {} bytes, mvcC {}", hints.extradata.GetSize(),
             hasMvc ? "found" : "not found");
  return hasMvc;
}

bool CDVDVideoCodecEdge264MVC::Open(CDVDStreamInfo& hints, CDVDCodecOptions& options)
{
  if (!m_api || !Supports(hints))
    return false;

  const auto config =
      MVC::ParseConfiguration({hints.extradata.GetData(), hints.extradata.GetSize()});
  m_hints = hints;
  m_nalLengthSize = config->nalLengthSize;

  Edge264MvcSettings settings;
  m_api->default_settings(&settings);
  settings.n_threads = static_cast<int32_t>(
      std::clamp(std::thread::hardware_concurrency(), 1u, 4u));

  if (m_api->open(&m_decoder, &settings) != EDGE264MVC_OK)
  {
    CLog::LogF(LOGERROR, "unable to open the decoder");
    return false;
  }

  for (const auto& nal : config->parameterSets)
    SendNal(nal, 0);

  m_processInfo.SetVideoDecoderName(GetName(), false);
  CLog::LogF(LOGINFO, "decoding MVC with edge264-mvc {}", m_api->version());
  return true;
}

bool CDVDVideoCodecEdge264MVC::SendNal(std::span<const uint8_t> nal, int64_t serial)
{
  for (;;)
  {
    const int ret = m_api->send_nal(m_decoder, nal.data(), nal.size(), 0, serial);
    if (ret != EDGE264MVC_AGAIN)
      return ret == EDGE264MVC_OK;

    const size_t queued = m_frames.size();
    ReceiveFrames();
    if (m_frames.size() == queued)
      return false;
  }
}

void CDVDVideoCodecEdge264MVC::ReceiveFrames()
{
  Edge264MvcFrame frame;
  while (m_api->receive_frame(m_decoder, &frame) == EDGE264MVC_OK)
    m_frames.push_back(frame);
}

void CDVDVideoCodecEdge264MVC::ReleaseFrames()
{
  for (const auto& frame : m_frames)
    m_api->release_frame(m_decoder, &frame);
  m_frames.clear();
}

bool CDVDVideoCodecEdge264MVC::AddData(const DemuxPacket& packet)
{
  if (!m_decoder || !packet.pData || packet.iSize <= 0)
    return true;

  const int64_t serial = ++m_serial;
  m_times[serial] = {packet.pts, packet.dts, packet.duration};
  while (m_times.size() > MAX_TRACKED_PACKETS)
    m_times.erase(m_times.begin());

  for (const auto& nal : MVC::SplitNalUnits({packet.pData, static_cast<size_t>(packet.iSize)},
                                            m_nalLengthSize))
  {
    if (!MVC::IsIgnoredNalUnit(nal))
      SendNal(nal, serial);
  }
  return true;
}

void CDVDVideoCodecEdge264MVC::Reset()
{
  ReleaseFrames();
  if (m_decoder)
    m_api->flush(m_decoder);
  m_times.clear();
  m_ended = false;
}

CDVDVideoCodec::VCReturn CDVDVideoCodecEdge264MVC::GetPicture(VideoPicture* pVideoPicture)
{
  if (!m_decoder)
    return VC_ERROR;

  if ((m_codecControlFlags & DVD_CODEC_CTRL_DRAIN) && !m_ended)
  {
    m_ended = true;
    m_api->send_end(m_decoder);
  }

  if (m_frames.empty())
    ReceiveFrames();

  if (m_frames.empty())
    return m_ended ? VC_EOF : VC_BUFFER;

  const Edge264MvcFrame frame = m_frames.front();
  m_frames.pop_front();

  if (frame.bit_depth_Y != 8 || frame.bit_depth_C != 8)
  {
    m_api->release_frame(m_decoder, &frame);
    CLog::LogF(LOGERROR, "{}-bit video is not supported", frame.bit_depth_Y);
    return VC_ERROR;
  }

  const int width = frame.width_Y;
  const int height = frame.height_Y;
  const int chromaHeight = frame.height_C;
  const int packedWidth = 2 * width;
  const int packedChromaWidth = 2 * frame.width_C;

  const int strideY = AlignUp(packedWidth, STRIDE_ALIGN);
  const int strideC = AlignUp(packedChromaWidth, STRIDE_ALIGN / 2);
  const int offsetU = strideY * height;
  const int offsetV = offsetU + strideC * chromaHeight;
  const int size = offsetV + strideC * chromaHeight;

  if (!m_pool || !m_pool->IsCompatible(AV_PIX_FMT_YUV420P, size))
  {
    m_pool = std::make_shared<CVideoBufferPoolSysMem>();
    m_pool->Configure(AV_PIX_FMT_YUV420P, size);
  }
  CVideoBuffer* buffer = m_pool->Get();
  if (!buffer || !buffer->GetMemPtr())
  {
    if (buffer)
      buffer->Release();
    m_api->release_frame(m_decoder, &frame);
    return VC_ERROR;
  }

  buffer->SetPixelFormat(AV_PIX_FMT_YUV420P);
  const int strides[YuvImage::MAX_PLANES] = {strideY, strideC, strideC};
  const int offsets[YuvImage::MAX_PLANES] = {0, offsetU, offsetV};
  buffer->SetDimensions(packedWidth, height, strides, offsets);

  uint8_t* planes[YuvImage::MAX_PLANES];
  buffer->GetPlanes(planes);

  // A base view without its dependent view is shown in both eyes
  for (int eye = 0; eye < 2; ++eye)
  {
    const auto& view = frame.views[frame.views[eye].planes[0] ? eye : 0];
    CopyPlane(planes[0] + eye * width, strideY, view.planes[0], frame.stride_Y, width, height);
    CopyPlane(planes[1] + eye * frame.width_C, strideC, view.planes[1], frame.stride_C,
              frame.width_C, chromaHeight);
    CopyPlane(planes[2] + eye * frame.width_C, strideC, view.planes[2], frame.stride_C,
              frame.width_C, chromaHeight);
  }

  PacketTimes times{DVD_NOPTS_VALUE, DVD_NOPTS_VALUE, 0.0};
  if (const auto it = m_times.find(frame.views[0].user_data); it != m_times.end())
    times = it->second;

  m_api->release_frame(m_decoder, &frame);

  pVideoPicture->Reset();
  pVideoPicture->videoBuffer = buffer;
  pVideoPicture->pixelFormat = AV_PIX_FMT_YUV420P;
  pVideoPicture->iWidth = packedWidth;
  pVideoPicture->iHeight = height;
  pVideoPicture->pts = times.pts;
  pVideoPicture->dts = times.dts;
  pVideoPicture->iDuration = times.duration;
  pVideoPicture->stereoMode = "left_right";
  pVideoPicture->color_space = m_hints.colorSpace;
  pVideoPicture->color_range = m_hints.colorRange == AVCOL_RANGE_JPEG ? 1 : 0;
  pVideoPicture->color_primaries = m_hints.colorPrimaries;
  pVideoPicture->color_transfer = m_hints.colorTransferCharacteristic;
  pVideoPicture->iFlags = 0;

  // The container's aspect is that of one view
  const double aspect = m_hints.aspect > 0.0 ? m_hints.aspect : static_cast<double>(width) / height;
  pVideoPicture->iDisplayWidth = static_cast<unsigned int>(2.0 * height * aspect + 0.5) & ~1u;
  pVideoPicture->iDisplayHeight = height;

  // Process info describes one view, not the packed frame
  if (width != m_width || height != m_height)
  {
    m_width = width;
    m_height = height;
    m_processInfo.SetVideoDimensions(width, height);
    m_processInfo.SetVideoDAR(static_cast<float>(aspect));
    m_processInfo.SetVideoPixelFormat("yuv420p");
  }

  return VC_PICTURE;
}

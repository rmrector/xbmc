/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "rendering/dx/DeviceResources.h"
#include "windowing/openxr/timing/XrGpuTimer.h"

#include <deque>
#include <vector>

#include <d3d11.h>
#include <wrl/client.h>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Times the command lists Kodi executes on the immediate context with timestamp queries.
 *
 * Every execute is one span; the spans of a frame are added up. Work that does not go through a
 * command list (e.g. video decoding on the video engine) is not included.
 */
class CXrD3D11GpuTimer : public IXrGpuTimer, public DX::ICommandListObserver
{
public:
  ~CXrD3D11GpuTimer() override { Release(); }

  //! Releases the queries; call before the device goes away.
  void Release();

  void BeginFrame() override {}
  void EndFrame() override { ++m_frame; }
  void TakeFinished(std::vector<float>& frameMs) override;

  void BeforeExecute(ID3D11DeviceContext* immediateContext) override;
  void AfterExecute(ID3D11DeviceContext* immediateContext) override;

private:
  struct Span
  {
    Microsoft::WRL::ComPtr<ID3D11Query> disjoint;
    Microsoft::WRL::ComPtr<ID3D11Query> start;
    Microsoft::WRL::ComPtr<ID3D11Query> end;
    uint64_t frame{0};
  };

  bool CreateSpan(ID3D11DeviceContext* context, Span& span) const;

  Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
  std::vector<Span> m_free;
  std::deque<Span> m_pending;
  Span m_current;
  bool m_active{false};
  uint64_t m_frame{0};
  CXrGpuFrameSums m_sums;
};

} // namespace KODI::WINDOWING::OPENXR

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/graphics/d3d11/XrD3D11GpuTimer.h"

namespace KODI::WINDOWING::OPENXR
{

namespace
{
// Results arrive within a few frames; more spans than this mean they are not being collected.
constexpr size_t MAX_PENDING_SPANS = 64;
} // namespace

void CXrD3D11GpuTimer::Release()
{
  m_free.clear();
  m_pending.clear();
  m_current = {};
  m_active = false;
  m_context.Reset();
}

bool CXrD3D11GpuTimer::CreateSpan(ID3D11DeviceContext* context, Span& span) const
{
  Microsoft::WRL::ComPtr<ID3D11Device> device;
  context->GetDevice(&device);

  D3D11_QUERY_DESC desc{D3D11_QUERY_TIMESTAMP_DISJOINT, 0};
  if (FAILED(device->CreateQuery(&desc, &span.disjoint)))
    return false;
  desc.Query = D3D11_QUERY_TIMESTAMP;
  return SUCCEEDED(device->CreateQuery(&desc, &span.start)) &&
         SUCCEEDED(device->CreateQuery(&desc, &span.end));
}

void CXrD3D11GpuTimer::BeforeExecute(ID3D11DeviceContext* immediateContext)
{
  m_context = immediateContext;

  if (!m_free.empty())
  {
    m_current = std::move(m_free.back());
    m_free.pop_back();
  }
  else if (m_pending.size() >= MAX_PENDING_SPANS || !CreateSpan(immediateContext, m_current))
  {
    m_active = false;
    return;
  }

  m_current.frame = m_frame;
  immediateContext->Begin(m_current.disjoint.Get());
  immediateContext->End(m_current.start.Get());
  m_active = true;
}

void CXrD3D11GpuTimer::AfterExecute(ID3D11DeviceContext* immediateContext)
{
  if (!m_active)
    return;

  immediateContext->End(m_current.end.Get());
  immediateContext->End(m_current.disjoint.Get());
  m_pending.emplace_back(std::move(m_current));
  m_current = {};
  m_active = false;
}

void CXrD3D11GpuTimer::TakeFinished(std::vector<float>& frameMs)
{
  if (!m_context)
    return;

  constexpr UINT FLAGS = D3D11_ASYNC_GETDATA_DONOTFLUSH;
  while (!m_pending.empty())
  {
    Span& span = m_pending.front();

    D3D11_QUERY_DATA_TIMESTAMP_DISJOINT disjoint{};
    UINT64 start = 0;
    UINT64 end = 0;
    if (m_context->GetData(span.disjoint.Get(), &disjoint, sizeof(disjoint), FLAGS) != S_OK ||
        m_context->GetData(span.start.Get(), &start, sizeof(start), FLAGS) != S_OK ||
        m_context->GetData(span.end.Get(), &end, sizeof(end), FLAGS) != S_OK)
      break;

    if (!disjoint.Disjoint && disjoint.Frequency > 0 && end >= start)
      m_sums.Add(span.frame, static_cast<float>(static_cast<double>(end - start) * 1000.0 /
                                                static_cast<double>(disjoint.Frequency)));

    m_free.emplace_back(std::move(span));
    m_pending.pop_front();
  }

  const uint64_t completeBefore = m_pending.empty() ? m_frame : m_pending.front().frame;
  const std::vector<float> frames = m_sums.Take(completeBefore);
  frameMs.insert(frameMs.end(), frames.begin(), frames.end());
}

} // namespace KODI::WINDOWING::OPENXR

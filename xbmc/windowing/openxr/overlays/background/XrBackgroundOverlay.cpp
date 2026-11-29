/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/background/XrBackgroundOverlay.h"

#include "guilib/GUITexture.h"

#include <cmath>

namespace KODI::WINDOWING::OPENXR
{

namespace
{
constexpr XrExtent2Di SIZE{16, 16};
} // namespace

XrExtent2Di CXrBackgroundOverlay::Size() const
{
  return SIZE;
}

bool CXrBackgroundOverlay::IsDue() const
{
  return m_placement.dimming != m_drawnDimming;
}

void CXrBackgroundOverlay::Draw(const XrOverlayFrame&)
{
  m_drawnDimming = m_placement.dimming;

  // The target is cleared transparent, which is all that is needed without dimming.
  const auto alpha = static_cast<KODI::UTILS::COLOR::Color>(std::lround(m_drawnDimming * 255.0f));
  if (alpha > 0)
  {
    CGUITexture::DrawQuad(
        CRect(0.0f, 0.0f, static_cast<float>(SIZE.width), static_cast<float>(SIZE.height)),
        alpha << 24);
  }
}

} // namespace KODI::WINDOWING::OPENXR

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/stats/XrStatsOverlay.h"

#include "ServiceBroker.h"
#include "guilib/GUITexture.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "windowing/openxr/overlays/stats/XrStatsPlacement.h"

namespace KODI::WINDOWING::OPENXR
{

namespace
{
//! Draws a thin frame around the text strip of an image of the given size.
void DrawBorder(int width, int height)
{
  constexpr KODI::UTILS::COLOR::Color BORDER_COLOR = 0x66FFFFFF;
  constexpr float THICKNESS = 2.0f;

  const XrRect2Di strip = ComputeStatsImageRect(width, height, false);
  const float x0 = static_cast<float>(strip.offset.x);
  const float y0 = static_cast<float>(strip.offset.y);
  const float x1 = x0 + static_cast<float>(strip.extent.width);
  const float y1 = y0 + static_cast<float>(strip.extent.height);

  CGUITexture::DrawQuad(CRect(x0, y0, x1, y0 + THICKNESS), BORDER_COLOR);
  CGUITexture::DrawQuad(CRect(x0, y1 - THICKNESS, x1, y1), BORDER_COLOR);
  CGUITexture::DrawQuad(CRect(x0, y0, x0 + THICKNESS, y1), BORDER_COLOR);
  CGUITexture::DrawQuad(CRect(x1 - THICKNESS, y0, x1, y1), BORDER_COLOR);
}
} // namespace

XrPlaceFn CXrStatsOverlay::Placer() const
{
  return &PlaceStatsPanel;
}

bool CXrStatsOverlay::IsEnabled() const
{
  const auto settingsComponent = CServiceBroker::GetSettingsComponent();
  return settingsComponent &&
         settingsComponent->GetSettings()->GetBool(CSettings::SETTING_VIDEOSCREEN_XRSTATS);
}

bool CXrStatsOverlay::IsDue()
{
  using namespace std::chrono_literals;
  const auto now = std::chrono::steady_clock::now();
  if (now - m_lastDraw < 250ms)
    return false;

  m_lastDraw = now;
  return true;
}

void CXrStatsOverlay::Draw(int width, int height, const XrOverlayFrame& frame)
{
  if (!m_initialized)
  {
    m_text.Initialize();
    m_initialized = true;
  }
  m_text.SetInfo(FormatStatsPanel(frame.stats()));

  CRect rect(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
  DrawBorder(width, height);
  m_text.Render(rect, rect, rect);
}

void CXrStatsOverlay::Release()
{
  m_text.Dispose();
  m_initialized = false;
}

} // namespace KODI::WINDOWING::OPENXR

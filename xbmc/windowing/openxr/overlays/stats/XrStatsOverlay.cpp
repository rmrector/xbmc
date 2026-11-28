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
#include "windowing/openxr/output/XrDebugText.h"
#include "windowing/openxr/overlays/stats/XrStatsPlacement.h"

namespace KODI::WINDOWING::OPENXR
{

namespace
{
// The text is laid out by libass, which sizes the font from the height of the frame it is given,
// not from the pixels the text ends up covering. It is given a full HD frame and the text takes
// the top left SIZE of it: the lines of the debug font with its margins.
constexpr XrExtent2Di FRAME{1920, 1080};
constexpr int LINE_HEIGHT = 36;
constexpr int PADDING = 32;
constexpr XrExtent2Di SIZE{960, PADDING + LINE_HEIGHT * static_cast<int>(STATS_PANEL_LINE_COUNT)};

//! Draws the background and a thin frame around the panel.
void DrawBackground()
{
  constexpr KODI::UTILS::COLOR::Color BACKGROUND_COLOR = 0x99000000;
  CGUITexture::DrawQuad(
      CRect(0.0f, 0.0f, static_cast<float>(SIZE.width), static_cast<float>(SIZE.height)),
      BACKGROUND_COLOR);
}

void DrawBorder()
{
  constexpr KODI::UTILS::COLOR::Color BORDER_COLOR = 0x66FFFFFF;
  constexpr float THICKNESS = 2.0f;

  const float x0 = 0.0f;
  const float y0 = 0.0f;
  const float x1 = static_cast<float>(SIZE.width);
  const float y1 = static_cast<float>(SIZE.height);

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

XrExtent2Di CXrStatsOverlay::Size() const
{
  return SIZE;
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

void CXrStatsOverlay::Draw(const XrOverlayFrame& frame)
{
  if (!m_initialized)
  {
    m_text.Initialize();
    m_initialized = true;
  }
  m_text.SetInfo(FormatStatsPanel(frame.stats()));

  CRect rect(0.0f, 0.0f, static_cast<float>(FRAME.width), static_cast<float>(FRAME.height));
  DrawBackground();
  DrawBorder();
  m_text.Render(rect, rect, rect);
}

void CXrStatsOverlay::Release()
{
  m_text.Dispose();
  m_initialized = false;
}

} // namespace KODI::WINDOWING::OPENXR

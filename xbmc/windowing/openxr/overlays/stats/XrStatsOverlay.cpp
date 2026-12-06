/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/stats/XrStatsOverlay.h"

#include "ServiceBroker.h"
#include "guilib/GUIFont.h"
#include "guilib/GUIFontManager.h"
#include "guilib/GUITextLayout.h"
#include "guilib/GUITexture.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "windowing/GraphicContext.h"
#include "windowing/WinSystem.h"
#include "windowing/openxr/output/XrDebugText.h"
#include "windowing/openxr/overlays/XrPanelDraw.h"
#include "windowing/openxr/overlays/stats/XrStatsPlacement.h"

namespace KODI::WINDOWING::OPENXR
{

namespace
{
constexpr int LINE_HEIGHT = 36;
constexpr int PADDING = 24;
constexpr float MARGIN = 12.0f;
constexpr float TEXT_HEIGHT = 36.0f;
constexpr XrExtent2Di SIZE{960, PADDING + LINE_HEIGHT * static_cast<int>(STATS_PANEL_LINE_COUNT)};

//! Draws the background and a thin frame around the panel.
void DrawBackground()
{
  constexpr KODI::UTILS::COLOR::Color BACKGROUND_COLOR = 0x99000000;
  DrawPanelQuad(CRect(0.0f, 0.0f, static_cast<float>(SIZE.width), static_cast<float>(SIZE.height)),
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

  DrawPanelQuad(CRect(x0, y0, x1, y0 + THICKNESS), BORDER_COLOR);
  DrawPanelQuad(CRect(x0, y1 - THICKNESS, x1, y1), BORDER_COLOR);
  DrawPanelQuad(CRect(x0, y0, x0 + THICKNESS, y1), BORDER_COLOR);
  DrawPanelQuad(CRect(x1 - THICKNESS, y0, x1, y1), BORDER_COLOR);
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

bool CXrStatsOverlay::IsDue() const
{
  using namespace std::chrono_literals;
  return !m_drawnWithFont || OpacityChanged() ||
         std::chrono::steady_clock::now() - m_lastDraw >= 250ms;
}

void CXrStatsOverlay::Draw(const XrOverlayFrame& frame)
{
  m_lastDraw = std::chrono::steady_clock::now();
  MarkOpacityDrawn();

  // The skin's fonts are not loaded when the session starts; draw again until they are.
  CGUIFont* font = g_fontManager.GetDefaultFont();
  m_drawnWithFont = font != nullptr;

  CGraphicContext& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
  gfx.SetRenderingResolution(gfx.GetResInfo(), false);
  const CXrPanelFade fade(Opacity());

  DrawBackground();
  DrawBorder();
  if (!font)
    return;

  // The font is scaled so that a line takes most of its row, whatever size the skin gives it.
  const float scale = TEXT_HEIGHT / font->GetTextHeight(1);
  gfx.AddTransform(TransformMatrix::CreateScaler(scale, scale));
  const XrPanelPalette palette = GetPanelPalette();
  CGUITextLayout textLayout(font, false);
  const std::vector<std::string> lines = FormatStatsPanel(frame.stats());
  for (size_t i = 0; i < lines.size(); ++i)
  {
    textLayout.Update(lines[i]);
    textLayout.Render(
        MARGIN / scale, (MARGIN + (static_cast<float>(i) + 0.5f) * LINE_HEIGHT) / scale, 0.0f,
        palette.text, 0, XBFONT_CENTER_Y | XBFONT_TRUNCATED, (SIZE.width - 2.0f * MARGIN) / scale);
  }
  gfx.RemoveTransform();
}

void CXrStatsOverlay::Release()
{
  m_drawnWithFont = false;
}

} // namespace KODI::WINDOWING::OPENXR

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/XrPanelDraw.h"

#include "ServiceBroker.h"
#include "guilib/GUIColorManager.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUITexture.h"
#include "utils/Geometry.h"
#include "windowing/GraphicContext.h"
#include "windowing/WinSystem.h"

#include <cmath>

namespace KODI::WINDOWING::OPENXR
{

namespace
{
constexpr float BORDER = 4.0f;
constexpr float PANEL_BORDER = 2.0f;
constexpr float DOT_SIZE = 14.0f;
constexpr float DOT_OUTLINE = 3.0f;
// Same look as the statistics panel.
constexpr KODI::UTILS::COLOR::Color PANEL_BACKGROUND = 0x99000000;
constexpr KODI::UTILS::COLOR::Color PANEL_EDGE = 0x66FFFFFF;
} // namespace

void DrawPanelQuad(const CRect& rect, KODI::UTILS::COLOR::Color color)
{
  CGUITexture::DrawQuad(
      rect, CServiceBroker::GetWinSystem()->GetGfxContext().MergeColor(color));
}

CXrPanelFade::CXrPanelFade(float opacity)
{
  CServiceBroker::GetWinSystem()->GetGfxContext().AddTransform(
      TransformMatrix::CreateFader(opacity));
}

CXrPanelFade::~CXrPanelFade()
{
  CServiceBroker::GetWinSystem()->GetGfxContext().RemoveTransform();
}

float PanelScale()
{
  if (const auto winSystem = CServiceBroker::GetWinSystem())
  {
    const int height = winSystem->GetGfxContext().GetResInfo().iHeight;
    if (height > 0)
      return static_cast<float>(height) / PANEL_REFERENCE_GUI_HEIGHT;
  }
  return 1.0f;
}

KODI::UTILS::COLOR::Color SkinColor(const char* name, KODI::UTILS::COLOR::Color fallback)
{
  const auto gui = CServiceBroker::GetGUI();
  const KODI::UTILS::COLOR::Color color = gui ? gui->GetColorManager().GetColor(name) : 0;
  return (color >> 24) != 0 ? color : fallback;
}

XrPanelPalette GetPanelPalette()
{
  return {SkinColor("bg_overlay", 0x30FFFFFF), SkinColor("button_focus", 0xFF12A0C7),
          SkinColor("white", 0xFFF0F0F0)};
}

void DrawPanelBackground(const XrExtent2Di& size, float scale)
{
  DrawPanelQuad(
      CRect(0.0f, 0.0f, static_cast<float>(size.width), static_cast<float>(size.height)),
      PANEL_BACKGROUND);
  DrawPanelFrame({{0, 0}, size}, PANEL_EDGE, PANEL_BORDER * scale);
}

void DrawPanelFrame(const XrRect2Di& rect, KODI::UTILS::COLOR::Color color, float thickness)
{
  const float x0 = static_cast<float>(rect.offset.x);
  const float y0 = static_cast<float>(rect.offset.y);
  const float x1 = x0 + static_cast<float>(rect.extent.width);
  const float y1 = y0 + static_cast<float>(rect.extent.height);

  DrawPanelQuad(CRect(x0, y0, x1, y0 + thickness), color);
  DrawPanelQuad(CRect(x0, y1 - thickness, x1, y1), color);
  DrawPanelQuad(CRect(x0, y0, x0 + thickness, y1), color);
  DrawPanelQuad(CRect(x1 - thickness, y0, x1, y1), color);
}

void DrawPanelButton(const XrRect2Di& rect,
                     bool hovered,
                     bool pressed,
                     const XrPanelPalette& palette,
                     float scale)
{
  const float x = static_cast<float>(rect.offset.x);
  const float y = static_cast<float>(rect.offset.y);
  DrawPanelQuad(CRect(x, y, x + static_cast<float>(rect.extent.width),
                              y + static_cast<float>(rect.extent.height)),
                        hovered ? palette.focus : palette.idle);
  if (hovered)
    DrawPanelFrame(rect, palette.text, (pressed ? 2.0f * BORDER : BORDER) * scale);
}

void DrawPanelCursor(const XrVector2f& position, float scale)
{
  const float half = DOT_SIZE * scale * 0.5f;
  const float outer = half + DOT_OUTLINE * scale;
  DrawPanelQuad(
      CRect(position.x - outer, position.y - outer, position.x + outer, position.y + outer),
      0xFF000000);
  DrawPanelQuad(
      CRect(position.x - half, position.y - half, position.x + half, position.y + half),
      0xFFFFFFFF);
}

bool SameCursorSpot(const std::optional<XrVector2f>& a, const std::optional<XrVector2f>& b)
{
  if (a.has_value() != b.has_value())
    return false;
  return !a || (std::fabs(a->x - b->x) < 1.0f && std::fabs(a->y - b->y) < 1.0f);
}

} // namespace KODI::WINDOWING::OPENXR

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "utils/ColorUtils.h"
#include "utils/Geometry.h"

#include <optional>

#include <openxr/openxr.h>

namespace KODI::WINDOWING::OPENXR
{

// What the interactive panels (actions, playback controls) share when they draw: the skin's
// colors and the look of a panel, a button and the pointer's cursor. Pixel sizes of the panels
// are for a GUI this high and scale with the real one.
constexpr float PANEL_REFERENCE_GUI_HEIGHT = 2160.0f;
constexpr float PANEL_TEXT_INDENT = 28.0f;

struct XrPanelPalette
{
  KODI::UTILS::COLOR::Color idle;
  KODI::UTILS::COLOR::Color focus;
  KODI::UTILS::COLOR::Color text;
};

//! Draws everything in its lifetime with the colors' alpha multiplied by \p opacity.
class CXrPanelFade
{
public:
  explicit CXrPanelFade(float opacity);
  ~CXrPanelFade();
  CXrPanelFade(const CXrPanelFade&) = delete;
  CXrPanelFade& operator=(const CXrPanelFade&) = delete;
};

//! The GUI height relative to the reference; 1 when there is no window system.
float PanelScale();

//! The current skin's colors (Estuary's names), with fixed fallbacks for skins that name theirs
//! differently.
XrPanelPalette GetPanelPalette();

//! A color of the current skin. A name the skin does not define is read as a hex number, which has
//! no alpha, so a color without alpha counts as missing and \p fallback applies.
KODI::UTILS::COLOR::Color SkinColor(const char* name, KODI::UTILS::COLOR::Color fallback);

//! A filled rectangle with the current fade applied (CGUITexture::DrawQuad does not apply it).
void DrawPanelQuad(const CRect& rect, KODI::UTILS::COLOR::Color color);

void DrawPanelBackground(const XrExtent2Di& size, float scale);
void DrawPanelFrame(const XrRect2Di& rect, KODI::UTILS::COLOR::Color color, float thickness);
//! A filled button; the hovered one gets the focus color and a frame, thicker while pressed.
void DrawPanelButton(const XrRect2Di& rect,
                     bool hovered,
                     bool pressed,
                     const XrPanelPalette& palette,
                     float scale);
void DrawPanelCursor(const XrVector2f& position, float scale);

//! Whether two cursor positions would be drawn at visibly different places.
bool SameCursorSpot(const std::optional<XrVector2f>& a, const std::optional<XrVector2f>& b);

} // namespace KODI::WINDOWING::OPENXR

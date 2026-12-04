/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/actions/XrActionPanelOverlay.h"

#include "ServiceBroker.h"
#include "guilib/GUIColorManager.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIFont.h"
#include "guilib/GUIFontManager.h"
#include "guilib/GUITextLayout.h"
#include "guilib/GUITexture.h"
#include "guilib/WindowIDs.h"
#include "input/actions/Action.h"
#include "input/actions/ActionIDs.h"
#include "messaging/ApplicationMessenger.h"
#include "resources/LocalizeStrings.h"
#include "resources/ResourcesComponent.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "windowing/GraphicContext.h"
#include "windowing/WinSystem.h"

#include <array>
#include <chrono>
#include <cmath>

namespace KODI::WINDOWING::OPENXR
{

namespace
{
struct Item
{
  //! Localized string of the label.
  uint32_t label;
  //! The action to run, or ACTION_NONE when the built-in function is run instead.
  int action;
  const char* builtin;
};

// What is useful at hand but not on the screen: the player debug overlays that the keyboard
// toggles with Ctrl+Shift+O and Alt+O, the codec info, and maintenance.
constexpr std::array ITEMS{
    Item{39974, ACTION_PLAYER_DEBUG, nullptr},
    Item{39975, ACTION_PLAYER_DEBUG_VIDEO, nullptr},
    Item{39976, ACTION_PLAYER_PROCESS_INFO, nullptr},
    Item{20191, ACTION_NONE, "ToggleDebug"},
    Item{20183, ACTION_NONE, "ReloadSkin()"},
    Item{10111, ACTION_NONE, "ActivateWindow(ShutdownMenu)"},
};

// The pixel sizes below are for a GUI this high.
constexpr float REFERENCE_GUI_HEIGHT = 2160.0f;
constexpr float BORDER = 4.0f;
constexpr float PANEL_BORDER = 2.0f;
constexpr float TEXT_INDENT = 28.0f;
constexpr float DOT_SIZE = 14.0f;
constexpr float DOT_OUTLINE = 3.0f;
// Same look as the statistics panel.
constexpr KODI::UTILS::COLOR::Color PANEL_BACKGROUND = 0x99000000;
constexpr KODI::UTILS::COLOR::Color PANEL_EDGE = 0x66FFFFFF;

//! Whether two hit points would be drawn at visibly different places.
bool SameSpot(const std::optional<XrVector2f>& a, const std::optional<XrVector2f>& b)
{
  if (a.has_value() != b.has_value())
    return false;
  return !a || (std::fabs(a->x - b->x) < 1.0f && std::fabs(a->y - b->y) < 1.0f);
}

//! A color of the current skin. A name the skin does not define is read as a hex number, which
//! has no alpha, so a color without alpha counts as missing and the fallback applies.
KODI::UTILS::COLOR::Color SkinColor(const char* name, KODI::UTILS::COLOR::Color fallback)
{
  const auto gui = CServiceBroker::GetGUI();
  const KODI::UTILS::COLOR::Color color = gui ? gui->GetColorManager().GetColor(name) : 0;
  return (color >> 24) != 0 ? color : fallback;
}

void DrawFrame(const XrRect2Di& rect, KODI::UTILS::COLOR::Color color, float t)
{
  const float x0 = static_cast<float>(rect.offset.x);
  const float y0 = static_cast<float>(rect.offset.y);
  const float x1 = x0 + static_cast<float>(rect.extent.width);
  const float y1 = y0 + static_cast<float>(rect.extent.height);

  CGUITexture::DrawQuad(CRect(x0, y0, x1, y0 + t), color);
  CGUITexture::DrawQuad(CRect(x0, y1 - t, x1, y1), color);
  CGUITexture::DrawQuad(CRect(x0, y0, x0 + t, y1), color);
  CGUITexture::DrawQuad(CRect(x1 - t, y0, x1, y1), color);
}
} // namespace

CXrActionPanelOverlay::CXrActionPanelOverlay() = default;

const XrPanelLayout& CXrActionPanelOverlay::Layout() const
{
  float scale = 1.0f;
  if (const auto winSystem = CServiceBroker::GetWinSystem())
  {
    const int height = winSystem->GetGfxContext().GetResInfo().iHeight;
    if (height > 0)
      scale = static_cast<float>(height) / REFERENCE_GUI_HEIGHT;
  }
  if (scale != m_scale)
  {
    m_scale = scale;
    m_layout = ComputePanelLayout(ITEMS.size(), scale);
    m_layoutChanged = true;
  }
  return m_layout;
}

XrPlaceFn CXrActionPanelOverlay::Placer() const
{
  return &PlaceActionPanel;
}

bool CXrActionPanelOverlay::IsEnabled() const
{
  const auto settingsComponent = CServiceBroker::GetSettingsComponent();
  return settingsComponent &&
         settingsComponent->GetSettings()->GetBool(CSettings::SETTING_VIDEOSCREEN_XRACTIONS);
}

bool CXrActionPanelOverlay::IsDue() const
{
  Layout();
  return !m_drawnWithFont || m_layoutChanged || m_drawnHover != m_hover ||
         m_drawnPressed != m_pressed || !SameSpot(m_drawnHit, m_hit);
}

void CXrActionPanelOverlay::Draw(const XrOverlayFrame&)
{
  // The skin's fonts and colors are not loaded when the session starts; draw again until they are.
  m_drawnWithFont = g_fontManager.GetDefaultFont() != nullptr;
  m_drawnHover = m_hover;
  m_drawnPressed = m_pressed;
  m_drawnHit = m_hit;

  CGraphicContext& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
  gfx.SetRenderingResolution(gfx.GetResInfo(), false);

  // Estuary's palette: the fallbacks apply to skins that name their colors differently.
  const auto idle = SkinColor("bg_overlay", 0x30FFFFFF);
  const auto focus = SkinColor("button_focus", 0xFF12A0C7);
  const auto text = SkinColor("white", 0xFFF0F0F0);

  const XrPanelLayout& layout = Layout();
  m_layoutChanged = false;
  const float k = m_scale;

  const XrRect2Di whole{{0, 0}, layout.size};
  CGUITexture::DrawQuad(CRect(0.0f, 0.0f, static_cast<float>(layout.size.width),
                              static_cast<float>(layout.size.height)),
                        PANEL_BACKGROUND);
  DrawFrame(whole, PANEL_EDGE, PANEL_BORDER * k);

  CGUIFont* font = g_fontManager.GetDefaultFont();
  CGUITextLayout textLayout(font, false);
  const auto& strings = CServiceBroker::GetResourcesComponent().GetLocalizeStrings();

  for (size_t i = 0; i < layout.buttons.size(); ++i)
  {
    const XrRect2Di& rect = layout.buttons[i];
    const bool hovered = static_cast<int>(i) == m_hover;
    const bool pressed = static_cast<int>(i) == m_pressed;
    const float x = static_cast<float>(rect.offset.x);
    const float y = static_cast<float>(rect.offset.y);
    const float w = static_cast<float>(rect.extent.width);
    const float h = static_cast<float>(rect.extent.height);

    CGUITexture::DrawQuad(CRect(x, y, x + w, y + h), hovered ? focus : idle);
    if (hovered)
      DrawFrame(rect, text, (pressed ? 2.0f * BORDER : BORDER) * k);

    if (font)
    {
      textLayout.Update(strings.Get(ITEMS[i].label));
      textLayout.Render(x + TEXT_INDENT * k, y + h * 0.5f, 0.0f, text, 0,
                        XBFONT_CENTER_Y | XBFONT_TRUNCATED, w - 2.0f * TEXT_INDENT * k);
    }
  }

  if (m_hit)
  {
    const float half = DOT_SIZE * k * 0.5f;
    const float outer = half + DOT_OUTLINE * k;
    CGUITexture::DrawQuad(
        CRect(m_hit->x - outer, m_hit->y - outer, m_hit->x + outer, m_hit->y + outer), 0xFF000000);
    CGUITexture::DrawQuad(CRect(m_hit->x - half, m_hit->y - half, m_hit->x + half, m_hit->y + half),
                          0xFFFFFFFF);
  }
}

void CXrActionPanelOverlay::Release()
{
  m_drawnWithFont = false;
  m_hover = -1;
  m_pressed = -1;
  m_hit.reset();
  m_drawnHit.reset();
}

XrGamepadState CXrActionPanelOverlay::Process(const XrGamepadState& state,
                                              const std::optional<XrPosef>& pointer,
                                              const XrPlacement& placement,
                                              const XrHapticSink& haptics)
{
  if (!IsEnabled())
  {
    m_interaction.Reset();
    m_hover = -1;
    m_pressed = -1;
    m_hit.reset();
    return state;
  }

  XrOverlayContext context;
  context.placement = placement;
  const XrPanelLayout& layout = Layout();
  context.imageRect = {{0, 0}, layout.size};
  const GuiQuad quad = PlaceActionPanel(context).quad;

  const double now =
      std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  const XrPanelInteractionResult result =
      m_interaction.Update(state, pointer, quad, layout.size, layout.buttons, now, haptics);

  m_hover = result.pointer.hover;
  m_pressed = result.pointer.pressed;
  m_hit = result.pointer.cursor;
  if (result.pointer.activated >= 0)
  {
    const Item& item = ITEMS[static_cast<size_t>(result.pointer.activated)];
    if (item.builtin)
      CServiceBroker::GetAppMessenger()->PostMsg(TMSG_EXECUTE_BUILT_IN, -1, -1, nullptr,
                                                 item.builtin);
    else
      CServiceBroker::GetAppMessenger()->PostMsg(TMSG_GUI_ACTION, WINDOW_INVALID, -1,
                                                 static_cast<void*>(new CAction(item.action)));
  }
  return result.state;
}

} // namespace KODI::WINDOWING::OPENXR

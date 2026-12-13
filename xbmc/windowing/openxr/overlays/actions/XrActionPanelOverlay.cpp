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
#include "windowing/openxr/overlays/XrPanelDraw.h"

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
  //! A boolean setting to invert instead of running an action, or nullptr.
  const char* toggleSetting;
};

// What is useful at hand but not on the screen: the player debug overlays that the keyboard
// toggles with Ctrl+Shift+O and Alt+O, the codec info, the surroundings toggle, and maintenance.
constexpr std::array ITEMS{
    Item{41024, ACTION_PLAYER_DEBUG, nullptr, nullptr},
    Item{41025, ACTION_PLAYER_DEBUG_VIDEO, nullptr, nullptr},
    Item{41026, ACTION_PLAYER_PROCESS_INFO, nullptr, nullptr},
    Item{41029, ACTION_NONE, nullptr, CSettings::SETTING_VIDEOSCREEN_XRPASSTHROUGH},
    Item{20191, ACTION_NONE, "ToggleDebug", nullptr},
    Item{20183, ACTION_NONE, "ReloadSkin()", nullptr},
    Item{10111, ACTION_NONE, "ActivateWindow(ShutdownMenu)", nullptr},
};
} // namespace

CXrActionPanelOverlay::CXrActionPanelOverlay() = default;

const XrPanelLayout& CXrActionPanelOverlay::Layout() const
{
  // Skin fonts are rasterized in proportion to the GUI height, so everything else is too.
  const float scale = PanelScale();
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
  return !m_drawnWithFont || m_layoutChanged || OpacityChanged() || m_drawnHover != m_hover ||
         m_drawnPressed != m_pressed || !SameCursorSpot(m_drawnHit, m_hit);
}

void CXrActionPanelOverlay::Draw(const XrOverlayFrame&)
{
  // The skin's fonts and colors are not loaded when the session starts; draw again until they are.
  m_drawnWithFont = g_fontManager.GetDefaultFont() != nullptr;
  m_drawnHover = m_hover;
  m_drawnPressed = m_pressed;
  m_drawnHit = m_hit;
  MarkOpacityDrawn();

  CGraphicContext& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
  gfx.SetRenderingResolution(gfx.GetResInfo(), false);

  const CXrPanelFade fade(Opacity());
  const XrPanelPalette palette = GetPanelPalette();

  const XrPanelLayout& layout = Layout();
  m_layoutChanged = false;
  const float k = m_scale;

  DrawPanelBackground(layout.size, k);

  CGUIFont* font = g_fontManager.GetDefaultFont();
  CGUITextLayout textLayout(font, false);
  const auto& strings = CServiceBroker::GetResourcesComponent().GetLocalizeStrings();

  for (size_t i = 0; i < layout.buttons.size(); ++i)
  {
    const XrRect2Di& rect = layout.buttons[i];
    DrawPanelButton(rect, static_cast<int>(i) == m_hover, static_cast<int>(i) == m_pressed,
                    palette, k);

    if (font)
    {
      const float x = static_cast<float>(rect.offset.x);
      const float y = static_cast<float>(rect.offset.y);
      const float w = static_cast<float>(rect.extent.width);
      const float h = static_cast<float>(rect.extent.height);
      textLayout.Update(strings.Get(ITEMS[i].label));
      textLayout.Render(x + PANEL_TEXT_INDENT * k, y + h * 0.5f, 0.0f, palette.text, 0,
                        XBFONT_CENTER_Y | XBFONT_TRUNCATED, w - 2.0f * PANEL_TEXT_INDENT * k);
    }
  }

  if (m_hit)
    DrawPanelCursor(*m_hit, k);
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
                                              const XrControllerPointers& pointers,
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

  const XrPanelMount& mount = placement.actionsMount;
  if (PointingHand(mount.hand) != m_pointingHand)
  {
    m_pointingHand = PointingHand(mount.hand);
    m_interaction = CXrPanelInteraction(m_pointingHand);
  }

  const double now =
      std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  const XrPanelInteractionResult result =
      m_interaction.Update(state, Opacity() > 0.0f ? pointers[static_cast<size_t>(mount.hand)] : std::nullopt, quad, layout.size, layout.buttons, now, haptics, placement.haptics);

  m_hover = result.pointer.hover;
  m_pressed = result.pointer.pressed;
  m_hit = result.pointer.cursor;
  if (result.pointer.activated >= 0)
  {
    const Item& item = ITEMS[static_cast<size_t>(result.pointer.activated)];
    if (item.toggleSetting)
    {
      const auto settings = CServiceBroker::GetSettingsComponent()->GetSettings();
      settings->SetBool(item.toggleSetting, !settings->GetBool(item.toggleSetting));
    }
    else if (item.builtin)
      CServiceBroker::GetAppMessenger()->PostMsg(TMSG_EXECUTE_BUILT_IN, -1, -1, nullptr,
                                                 item.builtin);
    else
      CServiceBroker::GetAppMessenger()->PostMsg(TMSG_GUI_ACTION, WINDOW_INVALID, -1,
                                                 static_cast<void*>(new CAction(item.action)));
  }
  return result.state;
}

} // namespace KODI::WINDOWING::OPENXR

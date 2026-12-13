/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/controls/XrControlsPanelOverlay.h"

#include "ServiceBroker.h"
#include "application/ApplicationComponents.h"
#include "application/ApplicationPlayer.h"
#include "guilib/GUIFont.h"
#include "guilib/GUIFontManager.h"
#include "guilib/GUITextLayout.h"
#include "guilib/GUITexture.h"
#include "messaging/ApplicationMessenger.h"
#include "resources/LocalizeStrings.h"
#include "resources/ResourcesComponent.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/StringUtils.h"
#include "windowing/GraphicContext.h"
#include "windowing/WinSystem.h"
#include "windowing/openxr/overlays/XrPanelDraw.h"

#include <array>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace KODI::WINDOWING::OPENXR
{

namespace
{
constexpr uint32_t STRING_PLAY = 208;
constexpr uint32_t STRING_PAUSE = 41050;
constexpr uint32_t STRING_STOP = 41051;

struct Item
{
  //! Localized string of the label, or 0 to show \ref text.
  uint32_t label;
  const char* text;
  const char* builtin;
};

// Shows Play or Pause by the player state.
constexpr size_t PLAY_PAUSE_INDEX = 2;
constexpr std::array ITEMS{
    Item{0, "|<", "PlayerControl(Previous)"},
    Item{0, "<<", "PlayerControl(SmallSkipBackward)"},
    Item{STRING_PLAY, nullptr, "PlayerControl(Play)"},
    Item{STRING_STOP, nullptr, "PlayerControl(Stop)"},
    Item{0, ">>", "PlayerControl(SmallSkipForward)"},
    Item{0, ">|", "PlayerControl(Next)"},
};

constexpr float BUTTON_TEXT_MARGIN = 8.0f;
constexpr KODI::UTILS::COLOR::Color BAR_BACKGROUND = 0x66FFFFFF;
} // namespace

CXrControlsPanelOverlay::CXrControlsPanelOverlay() = default;

std::string CXrControlsPanelOverlay::ButtonLabel(size_t index, bool paused)
{
  const auto& strings = CServiceBroker::GetResourcesComponent().GetLocalizeStrings();
  if (index == PLAY_PAUSE_INDEX)
    return strings.Get(paused ? STRING_PLAY : STRING_PAUSE);
  if (ITEMS[index].label != 0)
    return strings.Get(ITEMS[index].label);
  return ITEMS[index].text;
}

const XrControlsLayout& CXrControlsPanelOverlay::Layout() const
{
  const float scale = PanelScale();
  CGUIFont* font = g_fontManager.GetDefaultFont();
  // The skin font has its own pixel size, so the rows and buttons follow it.
  int textHeight = 0;
  int minButtonWidth = 0;
  if (font)
  {
    // Font metrics depend on the rendering resolution.
    CGraphicContext& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
    gfx.SetRenderingResolution(gfx.GetResInfo(), false);
    textHeight = static_cast<int>(std::ceil(font->GetTextHeight(1)));
    CGUITextLayout textLayout(font, false);
    for (size_t i = 0; i < ITEMS.size(); ++i)
      for (const bool paused : {false, true})
      {
        textLayout.Update(ButtonLabel(i, paused));
        minButtonWidth = std::max(
            minButtonWidth,
            static_cast<int>(std::ceil(textLayout.GetTextWidth() + 2.0f * BUTTON_TEXT_MARGIN * scale)));
      }
  }
  if (scale != m_scale || textHeight != m_textHeight || minButtonWidth != m_minButtonWidth)
  {
    m_scale = scale;
    m_textHeight = textHeight;
    m_minButtonWidth = minButtonWidth;
    m_layout = ComputeControlsLayout(ITEMS.size(), scale, textHeight, minButtonWidth);
    m_layoutChanged = true;
  }
  return m_layout;
}

CXrControlsPanelOverlay::PlaybackState CXrControlsPanelOverlay::ReadPlaybackState()
{
  PlaybackState status;
  const auto appPlayer = CServiceBroker::GetAppComponents().GetComponent<CApplicationPlayer>();
  if (appPlayer)
  {
    status.paused = appPlayer->IsPausedPlayback();
    status.timeMs = appPlayer->GetTime();
    status.totalMs = appPlayer->GetTotalTime();
  }
  return status;
}

XrPlaceFn CXrControlsPanelOverlay::Placer() const
{
  return &PlaceControlsPanel;
}

bool CXrControlsPanelOverlay::IsEnabled() const
{
  const auto settingsComponent = CServiceBroker::GetSettingsComponent();
  if (!settingsComponent ||
      !settingsComponent->GetSettings()->GetBool(CSettings::SETTING_VIDEOSCREEN_XRCONTROLS))
    return false;

  const auto appPlayer = CServiceBroker::GetAppComponents().GetComponent<CApplicationPlayer>();
  return appPlayer && appPlayer->IsPlaying();
}

bool CXrControlsPanelOverlay::IsDue() const
{
  Layout();
  const PlaybackState status = ReadPlaybackState();
  // The time is shown in whole seconds.
  const bool statusChanged = status.paused != m_drawnState.paused ||
                             status.timeMs / 1000 != m_drawnState.timeMs / 1000 ||
                             status.totalMs / 1000 != m_drawnState.totalMs / 1000;
  return !m_drawnWithFont || m_layoutChanged || OpacityChanged() || statusChanged || m_drawnHover != m_hover ||
         m_drawnPressed != m_pressed || !SameCursorSpot(m_drawnHit, m_hit);
}

void CXrControlsPanelOverlay::Draw(const XrOverlayFrame&)
{
  // The skin's fonts and colors are not loaded when the session starts; draw again until they are.
  m_drawnWithFont = g_fontManager.GetDefaultFont() != nullptr;
  m_drawnHover = m_hover;
  m_drawnPressed = m_pressed;
  m_drawnHit = m_hit;
  m_drawnState = ReadPlaybackState();
  MarkOpacityDrawn();

  // Measuring the font sets the rendering resolution, which drops a fade started before it.
  const XrControlsLayout& layout = Layout();
  m_layoutChanged = false;

  CGraphicContext& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
  gfx.SetRenderingResolution(gfx.GetResInfo(), false);

  const CXrPanelFade fade(Opacity());
  const XrPanelPalette palette = GetPanelPalette();
  const float k = m_scale;

  DrawPanelBackground(layout.size, k);

  CGUIFont* font = g_fontManager.GetDefaultFont();
  CGUITextLayout textLayout(font, false);

  if (font)
  {
    const std::string time =
        StringUtils::Format("{} / {}",
                            StringUtils::SecondsToTimeString(
                                static_cast<long>(m_drawnState.timeMs / 1000)),
                            StringUtils::SecondsToTimeString(
                                static_cast<long>(m_drawnState.totalMs / 1000)));
    textLayout.Update(time);
    textLayout.Render(static_cast<float>(layout.time.offset.x),
                      static_cast<float>(layout.time.offset.y) +
                          static_cast<float>(layout.time.extent.height) * 0.5f,
                      0.0f, palette.text, 0, XBFONT_CENTER_Y,
                      static_cast<float>(layout.time.extent.width));
  }

  const float barX = static_cast<float>(layout.bar.offset.x);
  const float barY = static_cast<float>(layout.bar.offset.y);
  const float barW = static_cast<float>(layout.bar.extent.width);
  const float barH = static_cast<float>(layout.bar.extent.height);
  DrawPanelQuad(CRect(barX, barY, barX + barW, barY + barH), BAR_BACKGROUND);
  DrawPanelQuad(
      CRect(barX, barY,
            barX + barW * ProgressFraction(m_drawnState.timeMs, m_drawnState.totalMs),
            barY + barH),
      palette.focus);

  for (size_t i = 0; i < layout.buttons.size(); ++i)
  {
    const XrRect2Di& rect = layout.buttons[i];
    DrawPanelButton(rect, static_cast<int>(i) == m_hover, static_cast<int>(i) == m_pressed,
                    palette, k);
    if (!font)
      continue;

    const std::string label = ButtonLabel(i, m_drawnState.paused);
    textLayout.Update(label);
    textLayout.Render(static_cast<float>(rect.offset.x) + static_cast<float>(rect.extent.width) * 0.5f,
                      static_cast<float>(rect.offset.y) + static_cast<float>(rect.extent.height) * 0.5f,
                      0.0f, palette.text, 0, XBFONT_CENTER_X | XBFONT_CENTER_Y,
                      static_cast<float>(rect.extent.width));
  }

  if (m_hit)
    DrawPanelCursor(*m_hit, k);
}

void CXrControlsPanelOverlay::Release()
{
  m_drawnWithFont = false;
  m_hover = -1;
  m_pressed = -1;
  m_hit.reset();
  m_drawnHit.reset();
}

XrGamepadState CXrControlsPanelOverlay::Process(const XrGamepadState& state,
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

  const XrPanelMount& mount = placement.controlsMount;
  if (PointingHand(mount.hand) != m_pointingHand)
  {
    m_pointingHand = PointingHand(mount.hand);
    m_interaction = CXrPanelInteraction(m_pointingHand);
  }

  XrOverlayContext context;
  context.placement = placement;
  const XrControlsLayout& layout = Layout();
  context.imageRect = {{0, 0}, layout.size};
  const GuiQuad quad = PlaceControlsPanel(context).quad;

  const double now =
      std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  const XrPanelInteractionResult result =
      m_interaction.Update(state, Opacity() > 0.0f ? pointers[static_cast<size_t>(mount.hand)] : std::nullopt, quad, layout.size,
                           layout.buttons, now, haptics, placement.haptics);

  m_hover = result.pointer.hover;
  m_pressed = result.pointer.pressed;
  m_hit = result.pointer.cursor;
  if (result.pointer.activated >= 0)
    CServiceBroker::GetAppMessenger()->PostMsg(
        TMSG_EXECUTE_BUILT_IN, -1, -1, nullptr,
        ITEMS[static_cast<size_t>(result.pointer.activated)].builtin);
  return result.state;
}

} // namespace KODI::WINDOWING::OPENXR

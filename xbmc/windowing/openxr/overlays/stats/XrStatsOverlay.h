/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "cores/VideoPlayer/VideoRenderers/DebugRenderer.h"
#include "windowing/openxr/overlays/XrOverlay.h"

#include <chrono>

namespace KODI::WINDOWING::OPENXR
{

//! Compositor, headset and Kodi figures, on while videoscreen.xrstats is set.
class CXrStatsOverlay : public IXrOverlay
{
public:
  XrLayerKind Layer() const override { return XrLayerKind::STATS_PANEL; }
  XrPlaceFn Placer() const override;
  XrExtent2Di Size() const override;

  bool IsEnabled() const override;
  bool IsDue() const override;
  void Draw(const XrOverlayFrame& frame) override;
  void Release() override;

private:
  CDebugRenderer m_text;
  bool m_initialized{false};
  std::chrono::steady_clock::time_point m_lastDraw{};
};

} // namespace KODI::WINDOWING::OPENXR

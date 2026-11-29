/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/overlays/XrOverlay.h"

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief The image of the layer behind the picture while the headset shows its surroundings.
 *
 * Transparent, or black with the dimming as alpha. The output submits it as a projection layer
 * that fills the view, in which every pixel is the same, so a small image is enough.
 */
class CXrBackgroundOverlay : public IXrOverlay
{
public:
  //! \param placement Where the dimming comes from; owned by the caller and outlives the overlay.
  explicit CXrBackgroundOverlay(const XrPlacement& placement) : m_placement(placement) {}

  XrLayerKind Layer() const override { return XrLayerKind::BACKGROUND; }
  XrPlaceFn Placer() const override { return nullptr; }
  XrExtent2Di Size() const override;

  bool IsEnabled() const override { return m_placement.passthrough; }
  bool IsDue() const override;
  void Draw(const XrOverlayFrame& frame) override;
  void Release() override { m_drawnDimming = -1.0f; }

private:
  const XrPlacement& m_placement;
  float m_drawnDimming{-1.0f};
};

} // namespace KODI::WINDOWING::OPENXR

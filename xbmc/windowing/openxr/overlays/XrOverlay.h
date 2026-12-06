/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/output/XrDebugText.h"
#include "windowing/openxr/output/XrPlacement.h"
#include "windowing/openxr/output/XrQuadLayout.h"

#include <functional>

#include <openxr/openxr.h>

namespace KODI::WINDOWING::OPENXR
{

//! What an overlay's placement depends on.
struct XrOverlayContext
{
  XrPlacement placement;
  //! The part of the overlay's image that is shown, as the overlay declared it.
  XrRect2Di imageRect{};
};

enum class XrOverlaySpace
{
  LOCAL,
  //! The grip pose of the left controller; the layer is left out while it is not tracked.
  LEFT_CONTROLLER,
  //! The grip pose of the right controller; the layer is left out while it is not tracked.
  RIGHT_CONTROLLER,
};

struct XrOverlayPlacement
{
  XrOverlaySpace space{XrOverlaySpace::LOCAL};
  GuiQuad quad{};
  //! Set by the output from the overlay's size, not by the placer.
  XrRect2Di imageRect{};
};

//! Pure, so that the output can call it from whichever thread submits the frame.
using XrPlaceFn = XrOverlayPlacement (*)(const XrOverlayContext& context);

//! Data for the frame being drawn, collected only when an overlay asks for it.
struct XrOverlayFrame
{
  std::function<XrDebugStats()> stats;
};

/*!
 * \brief A quad layer the XR backend draws itself, outside Kodi's video, subtitle and GUI layers.
 *
 * Declares the exact size in pixels it needs; the backend provides a target that is large enough
 * and shows only that part. Drawn with the GUI's own classes at pixel positions, from the top left.
 */
class IXrOverlay
{
public:
  virtual ~IXrOverlay() = default;

  //! The layer slot the overlay is drawn on and submitted as.
  virtual XrLayerKind Layer() const = 0;
  //! Null for XrLayerKind::BACKGROUND, which is not a quad.
  virtual XrPlaceFn Placer() const = 0;
  //! The size of the image the overlay draws, fixed for its lifetime.
  virtual XrExtent2Di Size() const = 0;

  //! When false the overlay is left out of the frame and Release() is called.
  virtual bool IsEnabled() const = 0;
  //! True when a redraw is due; drawing starts the next interval.
  virtual bool IsDue() const = 0;
  //! Draws the overlay into its freshly cleared target, in the rectangle of Size().
  virtual void Draw(const XrOverlayFrame& frame) = 0;
  //! Frees what the overlay holds while it is not shown.
  virtual void Release() = 0;

  //! How visible the overlay should be, 0 to 1. Kept in a few steps, so a fade is a few redraws.
  void SetOpacity(float opacity);
  float Opacity() const { return m_opacity; }

protected:
  //! True when the opacity is not the one drawn last; an overlay that fades adds it to IsDue().
  bool OpacityChanged() const { return m_opacity != m_drawnOpacity; }
  //! Called by Draw() of an overlay that fades, which draws with Opacity().
  void MarkOpacityDrawn() { m_drawnOpacity = m_opacity; }

private:
  float m_opacity{1.0f};
  float m_drawnOpacity{1.0f};
};

inline void IXrOverlay::SetOpacity(float opacity)
{
  constexpr float STEPS = 8.0f;
  const float clamped = opacity < 0.0f ? 0.0f : (opacity > 1.0f ? 1.0f : opacity);
  m_opacity = static_cast<float>(static_cast<int>(clamped * STEPS + 0.5f)) / STEPS;
}

} // namespace KODI::WINDOWING::OPENXR

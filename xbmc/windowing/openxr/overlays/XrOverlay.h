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
  //! Size of the swapchain image the overlay was drawn into.
  int imageWidth{0};
  int imageHeight{0};
  //! The runtime has a reference space at floor level.
  bool hasFloorSpace{false};
  //! Rows of the image count up from the bottom.
  bool imageOriginBottomLeft{false};
};

enum class XrOverlaySpace
{
  LOCAL,
  //! Floor level when the runtime has one, otherwise LOCAL.
  FLOOR,
};

struct XrOverlayPlacement
{
  XrOverlaySpace space{XrOverlaySpace::LOCAL};
  GuiQuad quad{};
  //! The part of the image that is shown on the quad.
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
 * Drawn into the GUI sized target of its layer with the GUI's own classes, at pixel positions.
 */
class IXrOverlay
{
public:
  virtual ~IXrOverlay() = default;

  //! The layer slot the overlay is drawn on and submitted as.
  virtual XrLayerKind Layer() const = 0;
  virtual XrPlaceFn Placer() const = 0;

  //! When false the overlay is left out of the frame and Release() is called.
  virtual bool IsEnabled() const = 0;
  //! True when a redraw is due; at most once per interval.
  virtual bool IsDue() = 0;
  /*!
   * \brief Draws the overlay into its freshly cleared target.
   * \param width Size of the target in pixels.
   */
  virtual void Draw(int width, int height, const XrOverlayFrame& frame) = 0;
  //! Frees what the overlay holds while it is not shown.
  virtual void Release() = 0;
};

} // namespace KODI::WINDOWING::OPENXR

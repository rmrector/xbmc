/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/overlays/XrOverlay.h"

#include <functional>
#include <memory>
#include <vector>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Binds the target of an overlay's layer, cleared and transparent, and reports its size, which must hold the overlay.
 * \return False when no image could be acquired.
 */
using XrBeginOverlay = std::function<bool(XrLayerKind kind, int& width, int& height)>;

//! Owns the overlays of a window system and decides each frame which of them is redrawn.
class CXrOverlayManager
{
public:
  void Add(std::unique_ptr<IXrOverlay> overlay);

  //! Redraws the overlays that are enabled and due, and releases those that are not enabled.
  void Render(const XrBeginOverlay& begin, const XrOverlayFrame& frame);

  //! True when Render() would draw or release an overlay.
  bool NeedsFrame() const;

  //! True when an overlay is drawn on the layer.
  bool HasOverlay(XrLayerKind kind) const;
  //! True while the overlay on the layer has drawn an image that is to be shown.
  bool IsActive(XrLayerKind kind) const;

  template<typename Fn>
  void ForEach(Fn&& fn)
  {
    for (Entry& entry : m_entries)
      fn(*entry.overlay);
  }

  template<typename Fn>
  void ForEach(Fn&& fn) const
  {
    for (const Entry& entry : m_entries)
      fn(*entry.overlay);
  }

private:
  struct Entry
  {
    std::unique_ptr<IXrOverlay> overlay;
    bool active{false};
  };

  std::vector<Entry> m_entries;
};

} // namespace KODI::WINDOWING::OPENXR

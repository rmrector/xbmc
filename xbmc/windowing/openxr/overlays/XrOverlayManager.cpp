/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/XrOverlayManager.h"

#include <utility>

namespace KODI::WINDOWING::OPENXR
{

void CXrOverlayManager::Add(std::unique_ptr<IXrOverlay> overlay)
{
  m_entries.push_back({std::move(overlay), false});
}

void CXrOverlayManager::Render(const XrBeginOverlay& begin, const XrOverlayFrame& frame)
{
  for (Entry& entry : m_entries)
  {
    IXrOverlay& overlay = *entry.overlay;
    if (!overlay.IsEnabled())
    {
      if (entry.active)
        overlay.Release();
      entry.active = false;
      continue;
    }

    // Between redraws the layer keeps showing its last image.
    if (!overlay.IsDue())
      continue;

    int width = 0;
    int height = 0;
    if (!begin(overlay.Layer(), width, height))
      continue;

    const XrExtent2Di size = overlay.Size();
    if (width < size.width || height < size.height)
      continue;

    overlay.Draw(frame);
    entry.active = true;
  }
}

bool CXrOverlayManager::NeedsFrame() const
{
  for (const Entry& entry : m_entries)
  {
    if (entry.overlay->IsEnabled() ? entry.overlay->IsDue() : entry.active)
      return true;
  }
  return false;
}

bool CXrOverlayManager::HasOverlay(XrLayerKind kind) const
{
  for (const Entry& entry : m_entries)
  {
    if (entry.overlay->Layer() == kind)
      return true;
  }
  return false;
}

bool CXrOverlayManager::IsActive(XrLayerKind kind) const
{
  for (const Entry& entry : m_entries)
  {
    if (entry.overlay->Layer() == kind)
      return entry.active;
  }
  return false;
}

} // namespace KODI::WINDOWING::OPENXR

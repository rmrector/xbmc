/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "XrQuadLayout.h"

namespace KODI::WINDOWING::OPENXR
{

GuiQuad ComputeGuiQuad(float distance, float width, int guiWidth, int guiHeight)
{
  GuiQuad quad{};
  quad.pose.orientation.w = 1.0f;
  quad.pose.position.z = -distance;
  quad.size.width = width;
  quad.size.height = guiWidth > 0 ? width * static_cast<float>(guiHeight) / guiWidth : 0.0f;
  return quad;
}

GuiQuad ComputeLayerQuad(XrLayerKind kind,
                         float distance,
                         float width,
                         float step,
                         int guiWidth,
                         int guiHeight)
{
  return ComputeGuiQuad(distance - step * static_cast<float>(kind), width, guiWidth, guiHeight);
}

} // namespace KODI::WINDOWING::OPENXR

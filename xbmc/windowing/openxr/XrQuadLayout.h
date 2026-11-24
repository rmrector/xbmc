/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <openxr/openxr.h>

namespace KODI::WINDOWING::OPENXR
{

struct GuiQuad
{
  XrPosef pose;
  XrExtent2Df size;
};

/*!
 * \brief Places the GUI quad straight ahead of the LOCAL space origin, facing it.
 * \param distance Distance from the origin in meters.
 * \param width Quad width in meters; the height follows the GUI aspect ratio.
 * \param guiWidth GUI render width in pixels.
 * \param guiHeight GUI render height in pixels.
 */
GuiQuad ComputeGuiQuad(float distance, float width, int guiWidth, int guiHeight);

//! Layers of the picture, from the farthest to the nearest; also the order they are drawn in.
enum class XrLayerKind
{
  VIDEO,
  SUBTITLES,
  GUI,
};

constexpr int XR_LAYER_COUNT = 3;

/*!
 * \brief Places one layer of the picture.
 *
 * The video sits at \p distance; each following layer is \p step meters nearer. All layers have
 * the same size.
 */
GuiQuad ComputeLayerQuad(XrLayerKind kind,
                         float distance,
                         float width,
                         float step,
                         int guiWidth,
                         int guiHeight);

} // namespace KODI::WINDOWING::OPENXR

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <array>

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

//! A quad submitted for a layer: the eye image it samples and the eyes that see it.
struct EyeQuad
{
  int image;
  XrEyeVisibility visibility;
};

struct EyeQuads
{
  int count{0};
  std::array<EyeQuad, 2> quads{};
};

/*!
 * \brief Chooses the quads that present a layer.
 * \param perEye The layer was rendered once per eye; otherwise only the left image was.
 * \param hasImage Which eye images hold a released frame.
 *
 * A layer rendered per eye is shown only when both images exist, so an eye never shows an
 * older frame than the other.
 */
EyeQuads ChooseEyeQuads(bool perEye, const std::array<bool, 2>& hasImage);

} // namespace KODI::WINDOWING::OPENXR

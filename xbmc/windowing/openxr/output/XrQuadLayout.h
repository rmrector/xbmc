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
  //! Statistics on the floor; placed with ComputeFloorQuad, not as a step of the others.
  STATS_PANEL,
};

constexpr int XR_LAYER_COUNT = 4;

//! How much nearer than the video each layer is, in meters.
struct LayerOffsets
{
  float subtitles;
  float gui;
};

/*!
 * \brief Places one layer of the picture.
 *
 * The video sits at \p distance; the subtitles and the GUI are nearer by their own offset. All
 * layers have the same size.
 */
GuiQuad ComputeLayerQuad(XrLayerKind kind,
                         float distance,
                         float width,
                         const LayerOffsets& offsets,
                         int guiWidth,
                         int guiHeight);

/*!
 * \brief Places the statistics layer on the floor in front of the screen.
 * \param screenDistance Distance of the screen from the origin in meters.
 * \param towardOrigin How far in front of the screen's plane the quad's near edge is, in meters.
 * \param width Quad width in meters; the height follows the GUI aspect ratio.
 * \param tiltDegrees 0 lies the quad flat on the floor, 90 stands it up facing the origin.
 * \param floorHeight Height of the floor in the reference space, in meters.
 *
 * The quad's bottom edge is its near edge and stays on the floor when tilted, so the image reads
 * upright from the origin.
 */
GuiQuad ComputeFloorQuad(float screenDistance,
                         float towardOrigin,
                         float width,
                         float tiltDegrees,
                         float floorHeight,
                         int guiWidth,
                         int guiHeight);

/*!
 * \brief The strip of the statistics image that holds the text.
 *
 * The text is drawn at the top of an image of the GUI's size, so only that strip is submitted
 * and sized. \p originBottomLeft is true where image rows count up from the bottom (OpenGL).
 */
XrRect2Di ComputeStatsImageRect(int width, int height, bool originBottomLeft);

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

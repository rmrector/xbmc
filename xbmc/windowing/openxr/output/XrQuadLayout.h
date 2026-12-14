/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <array>
#include <optional>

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

/*!
 * \brief Rotates a pose about the x axis through the LOCAL origin, moving it along a vertical
 *        circle and turning it with it.
 * \param degrees Positive raises the pose.
 */
XrPosef PitchAboutOrigin(const XrPosef& pose, float degrees);

//! Layers of the picture, from the farthest to the nearest; also the order they are drawn in.
enum class XrLayerKind
{
  //! Shows or darkens the surroundings behind the picture; submitted as a projection layer, not a quad.
  BACKGROUND,
  VIDEO,
  SUBTITLES,
  GUI,
  //! Statistics on a controller; not a step of the others.
  STATS_PANEL,
  //! Kodi actions on a controller, pointed at with the other.
  ACTION_PANEL,
  //! Playback controls on a controller, pointed at with the other.
  CONTROLS_PANEL,
};

constexpr int XR_LAYER_COUNT = 7;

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

//! A layer on a vertical cylinder; the visible arc is centered on -z of \p pose.
struct GuiCylinder
{
  XrPosef pose;
  float radius;
  float centralAngle;
  float aspectRatio;
};

/*!
 * \brief Places one layer of the picture on a cylinder, or returns nothing when it stays flat.
 * \param curvature 0 is flat; 1 puts the cylinder's axis at the viewer, so the screen is the same
 *        distance from the viewer everywhere. In between, the axis is behind the viewer.
 *
 * The arc length equals the quad's width, so the layer has the same size as its flat version, and
 * every layer shares the axis of the video's cylinder.
 */
std::optional<GuiCylinder> ComputeLayerCylinder(XrLayerKind kind,
                                                float distance,
                                                float width,
                                                const LayerOffsets& offsets,
                                                int guiWidth,
                                                int guiHeight,
                                                float curvature);

//! The part of a layer's image that is submitted, and where it sits within the full layer.
struct VideoCrop
{
  XrRect2Di imageRect;
  //! Width and height of the part as shares of the full layer.
  float scaleX;
  float scaleY;
  //! Offset of the part's center from the layer's center as shares of the full width (right is
  //! positive) and height (up is positive).
  float offsetX;
  float offsetY;
};

/*!
 * \brief The part of a video layer's image that holds the picture.
 * \param rect The picture in image pixels counted from the top left; may exceed the image.
 * \return Nothing when the picture fills the image or is empty, so the layer stays whole.
 */
std::optional<VideoCrop> ComputeVideoCrop(const XrRect2Di& rect,
                                          int imageWidth,
                                          int imageHeight,
                                          bool originBottomLeft);

//! Shrinks a flat layer to \p crop, keeping the pixel density. The quad must face -z.
GuiQuad ApplyVideoCrop(const GuiQuad& quad, const VideoCrop& crop);

//! Shrinks a curved layer to \p crop, keeping the pixel density.
GuiCylinder ApplyVideoCrop(const GuiCylinder& cylinder, const VideoCrop& crop);

/*!
 * \brief The part of an overlay's target image that the overlay draws in and that is submitted.
 *
 * The overlay draws at the top left of the target, \p size pixels large. \p originBottomLeft is
 * true where image rows count up from the bottom (OpenGL).
 */
XrRect2Di ComputeOverlayImageRect(const XrExtent2Di& size, int imageHeight, bool originBottomLeft);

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
 *
 * With \p splitShared a layer that has only the left image is still submitted as a left and a right
 * quad, so its quad count does not change with the right eye pass.
 */
EyeQuads ChooseEyeQuads(bool perEye, const std::array<bool, 2>& hasImage, bool splitShared = false);

} // namespace KODI::WINDOWING::OPENXR

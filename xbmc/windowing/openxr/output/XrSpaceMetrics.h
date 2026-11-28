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

enum class XrTracking
{
  NONE,
  //! The runtime reports a valid pose it is not tracking, e.g. a prediction.
  ESTIMATED,
  TRACKED,
};

//! Where the head is, relative to the LOCAL origin and to the floor; lengths in meters.
struct XrSpaceInfo
{
  bool floorKnown{false};
  //! Height of the LOCAL origin above the floor; valid when floorKnown.
  float originAboveFloor{0.0f};
  bool headKnown{false};
  XrVector3f headPosition{};
  //! Rotation about the vertical axis in degrees, positive towards the left.
  float headYaw{0.0f};
  XrTracking positionTracking{XrTracking::NONE};
  XrTracking rotationTracking{XrTracking::NONE};
};

enum class XrStageBounds
{
  //! The runtime has no STAGE space, or it was not asked yet.
  UNKNOWN,
  //! STAGE exists but has no play area.
  UNAVAILABLE,
  AVAILABLE,
};

struct XrStageInfo
{
  XrStageBounds bounds{XrStageBounds::UNKNOWN};
  XrExtent2Df size{};
};

//! How well a pose is known, from the flags of an xrLocateSpace result.
XrTracking ClassifyTracking(XrSpaceLocationFlags flags,
                            XrSpaceLocationFlags validBit,
                            XrSpaceLocationFlags trackedBit);

//! The play area from the result of xrGetReferenceSpaceBoundsRect.
XrStageInfo ClassifyStageBounds(XrResult result, const XrExtent2Df& extent);

//! Rotation about +y in degrees, 0 when facing -z, positive towards the left; -180 to 180.
float ComputeYawDegrees(const XrQuaternionf& orientation);

//! Horizontal angle in degrees covered by a flat quad \p width wide at \p distance; 0 if invalid.
float ComputeScreenAngleDegrees(float width, float distance);

//! Pixels per degree at the center of a flat quad showing \p pixels across \p width at
//! \p distance; 0 if invalid.
float ComputeQuadPixelsPerDegree(int pixels, float width, float distance);

//! Pixels per degree at the center of a view \p pixels wide with the given field of view; 0 if
//! invalid.
float ComputeViewPixelsPerDegree(int pixels, const XrFovf& fov);

} // namespace KODI::WINDOWING::OPENXR

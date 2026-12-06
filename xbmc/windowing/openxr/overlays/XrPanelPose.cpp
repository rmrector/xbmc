/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/XrPanelPose.h"

#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace KODI::WINDOWING::OPENXR
{

namespace
{
struct Vec3
{
  float x;
  float y;
  float z;
};

constexpr Vec3 Cross(const Vec3& a, const Vec3& b)
{
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

// Angle of the book's normal from -y towards -x, in the grip's x-y plane.
constexpr float BOOK_TILT_RADIANS = 45 * M_PI / 180;
// Anchor the plan along the normal and towards where the grip points (-z).
constexpr float BOOK_OFFSET_ALONG_NORMAL = 0.06f;
constexpr float BOOK_OFFSET_FORWARD = 0.03f;
// How far the anchored edge is moved along the plane, away from the grip center.
constexpr float BOOK_EDGE_SHIFT = -0.03f;

constexpr float UNDERSIDE_OFFSET = 0.05f;

//! The orientation whose x, y and z axes are \p x, \p y and \p z (a right handed basis).
XrQuaternionf FromAxes(const Vec3& x, const Vec3& y, const Vec3& z)
{
  const float trace = x.x + y.y + z.z;
  XrQuaternionf q;
  if (trace > 0.0f)
  {
    const float s = std::sqrt(trace + 1.0f) * 2.0f;
    q = {(y.z - z.y) / s, (z.x - x.z) / s, (x.y - y.x) / s, 0.25f * s};
  }
  else if (x.x > y.y && x.x > z.z)
  {
    const float s = std::sqrt(1.0f + x.x - y.y - z.z) * 2.0f;
    q = {0.25f * s, (y.x + x.y) / s, (z.x + x.z) / s, (y.z - z.y) / s};
  }
  else if (y.y > z.z)
  {
    const float s = std::sqrt(1.0f + y.y - x.x - z.z) * 2.0f;
    q = {(y.x + x.y) / s, 0.25f * s, (z.y + y.z) / s, (z.x - x.z) / s};
  }
  else
  {
    const float s = std::sqrt(1.0f + z.z - x.x - y.y) * 2.0f;
    q = {(z.x + x.z) / s, (z.y + y.z) / s, 0.25f * s, (x.y - y.x) / s};
  }
  return q;
}

XrPosef BookPose(XrHand hand, float width)
{
  const float s = std::sin(BOOK_TILT_RADIANS);
  const float c = std::cos(BOOK_TILT_RADIANS);

  // The right hand: the page faces away from the controller's x-y plane origin towards (-s, -c),
  // its top is along -z and it extends to the right, along (-c, s).
  Vec3 normal{-s, -c, 0.0f};
  Vec3 along{-c, s, 0.0f};
  const Vec3 up{0.0f, 0.0f, -1.0f};
  Vec3 anchor{-s * BOOK_OFFSET_ALONG_NORMAL, -c * BOOK_OFFSET_ALONG_NORMAL, -BOOK_OFFSET_FORWARD};
  anchor = {anchor.x + along.x * BOOK_EDGE_SHIFT, anchor.y + along.y * BOOK_EDGE_SHIFT,
            anchor.z + along.z * BOOK_EDGE_SHIFT};

  // The left hand is the mirror image across x = 0.
  if (hand == XrHand::LEFT)
  {
    normal.x = -normal.x;
    along.x = -along.x;
    anchor.x = -anchor.x;
  }

  // The viewer's right is up x normal. For the right hand it is the direction the page extends
  // in; reflected, the page extends the other way and the text still reads normally.
  const Vec3 right = Cross(up, normal);

  XrPosef pose;
  pose.orientation = FromAxes(right, up, normal);
  const float half = width * 0.5f;
  pose.position = {anchor.x + along.x * half, anchor.y + along.y * half, anchor.z + along.z * half};
  return pose;
}
} // namespace

XrOverlayPlacement PlacePanelOnController(const XrPanelMount& mount,
                                          float width,
                                          const XrExtent2Di& image)
{
  XrOverlayPlacement result;
  result.space = SpaceOfHand(mount.hand);
  if (mount.pose == XrPanelPose::BOOK)
    result.quad.pose = BookPose(mount.hand, width);
  else
    result.quad.pose = {{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, UNDERSIDE_OFFSET}};

  result.quad.size.width = width;
  result.quad.size.height =
      image.width > 0 ? width * static_cast<float>(image.height) / static_cast<float>(image.width)
                      : 0.0f;
  return result;
}

} // namespace KODI::WINDOWING::OPENXR

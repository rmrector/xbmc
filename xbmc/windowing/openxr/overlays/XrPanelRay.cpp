/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/overlays/XrPanelRay.h"

namespace KODI::WINDOWING::OPENXR
{

namespace
{
XrVector3f Rotate(const XrQuaternionf& q, const XrVector3f& v)
{
  // v' = v + 2w(u x v) + 2u x (u x v), u = (x, y, z)
  const XrVector3f cross{q.y * v.z - q.z * v.y, q.z * v.x - q.x * v.z, q.x * v.y - q.y * v.x};
  const XrVector3f cross2{q.y * cross.z - q.z * cross.y, q.z * cross.x - q.x * cross.z,
                          q.x * cross.y - q.y * cross.x};
  return {v.x + 2.0f * (q.w * cross.x + cross2.x), v.y + 2.0f * (q.w * cross.y + cross2.y),
          v.z + 2.0f * (q.w * cross.z + cross2.z)};
}

float Dot(const XrVector3f& a, const XrVector3f& b)
{
  return a.x * b.x + a.y * b.y + a.z * b.z;
}
} // namespace

std::optional<XrVector2f> IntersectQuadPlane(const XrPosef& ray, const GuiQuad& quad)
{
  if (quad.size.width <= 0.0f || quad.size.height <= 0.0f)
    return std::nullopt;

  const XrVector3f direction = Rotate(ray.orientation, {0.0f, 0.0f, -1.0f});
  const XrVector3f normal = Rotate(quad.pose.orientation, {0.0f, 0.0f, 1.0f});

  const float facing = Dot(direction, normal);
  if (facing >= -1e-6f)
    return std::nullopt;

  const XrVector3f toPlane{quad.pose.position.x - ray.position.x,
                           quad.pose.position.y - ray.position.y,
                           quad.pose.position.z - ray.position.z};
  const float distance = Dot(toPlane, normal) / facing;
  if (distance <= 0.0f)
    return std::nullopt;

  const XrVector3f hit{ray.position.x + distance * direction.x - quad.pose.position.x,
                       ray.position.y + distance * direction.y - quad.pose.position.y,
                       ray.position.z + distance * direction.z - quad.pose.position.z};
  const XrQuaternionf inverse{-quad.pose.orientation.x, -quad.pose.orientation.y,
                              -quad.pose.orientation.z, quad.pose.orientation.w};
  const XrVector3f local = Rotate(inverse, hit);

  return XrVector2f{local.x / quad.size.width + 0.5f, 0.5f - local.y / quad.size.height};
}

std::optional<XrVector2f> IntersectQuad(const XrPosef& ray, const GuiQuad& quad)
{
  const std::optional<XrVector2f> hit = IntersectQuadPlane(ray, quad);
  if (!hit || hit->x < 0.0f || hit->x > 1.0f || hit->y < 0.0f || hit->y > 1.0f)
    return std::nullopt;
  return hit;
}

} // namespace KODI::WINDOWING::OPENXR

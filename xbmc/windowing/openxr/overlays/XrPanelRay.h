/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/overlays/XrOverlay.h"

#include <optional>

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Where a ray meets the plane of a quad, the quad's bounds ignored.
 * \param ray Pose of the ray origin; the ray runs along its -z axis. In the quad's space.
 * \return The point as fractions of the quad's width and height from its top left (outside 0..1
 *         when off the quad), or nothing when the ray comes from behind or is parallel.
 */
std::optional<XrVector2f> IntersectQuadPlane(const XrPosef& ray, const GuiQuad& quad);

/*!
 * \brief Where a ray hits the front of a quad.
 * \return The point as fractions of the quad's width and height from its top left, or nothing when
 *         the ray misses or comes from behind.
 */
std::optional<XrVector2f> IntersectQuad(const XrPosef& ray, const GuiQuad& quad);

} // namespace KODI::WINDOWING::OPENXR

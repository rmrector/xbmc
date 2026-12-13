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

//! The pose \p local given in the space of \p parent (the pose of \p parent applied to it).
XrPosef ComposePoses(const XrPosef& parent, const XrPosef& local);

/*!
 * \brief How visible a panel is, 0 to 1, from its pose in the head's space (the head looks along -z).
 *
 * A panel is shown when it faces the viewer. The angle it may be turned away by is wide near the
 * center of the view, so it can be found, and narrow towards the edge. It fades out over the last
 * part of that angle, and towards the edge and behind the viewer.
 *
 * \param turnScale Multiplies the angle a panel may be turned away by.
 */
float ComputePanelOpacity(const XrPosef& panelInHead, float turnScale = 1.0f);

} // namespace KODI::WINDOWING::OPENXR

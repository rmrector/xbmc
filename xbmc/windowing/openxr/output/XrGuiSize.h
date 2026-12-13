/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

namespace KODI::WINDOWING::OPENXR
{

//! Values of the setting videoscreen.xrguiaspect.
enum class XrGuiAspect
{
  DISPLAY = 0,
  ULTRAWIDE_21_9 = 1,
  SUPERWIDE_32_9 = 2,
  ULTRAWIDE_21_9_1080 = 3,
  SUPERWIDE_32_9_1080 = 4,
  STANDARD_16_9 = 5,
  STANDARD_16_9_1080 = 6,
};

struct XrGuiSize
{
  int width{0};
  int height{0};
};

/*!
 * \brief Size in pixels of the GUI for a value of the aspect setting.
 *
 * The wide aspects come in two sizes: one near the pixel count of 3840x2160, and one
 * that is 1080 lines high, the height the skins are laid out for.
 * \return 0x0 when the GUI follows the display, and for values that are not an aspect.
 */
XrGuiSize ComputeGuiSize(int aspect);

} // namespace KODI::WINDOWING::OPENXR

/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/output/XrGuiSize.h"

namespace KODI::WINDOWING::OPENXR
{

XrGuiSize ComputeGuiSize(int aspect)
{
  switch (static_cast<XrGuiAspect>(aspect))
  {
    case XrGuiAspect::ULTRAWIDE_21_9:
      return {4480, 1920};
    case XrGuiAspect::SUPERWIDE_32_9:
      return {5120, 1440};
    case XrGuiAspect::ULTRAWIDE_21_9_1080:
      return {2560, 1080};
    case XrGuiAspect::SUPERWIDE_32_9_1080:
      return {3840, 1080};
    case XrGuiAspect::STANDARD_16_9:
      return {3840, 2160};
    case XrGuiAspect::STANDARD_16_9_1080:
      return {1920, 1080};
    case XrGuiAspect::DISPLAY:
      break;
  }
  return {};
}

} // namespace KODI::WINDOWING::OPENXR

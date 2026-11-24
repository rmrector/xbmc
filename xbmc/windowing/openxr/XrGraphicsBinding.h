/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <cstdint>
#include <vector>

#include <openxr/openxr.h>

namespace KODI::WINDOWING::OPENXR
{

//! Graphics API specific part of an OpenXR session.
class IXrGraphicsBinding
{
public:
  virtual ~IXrGraphicsBinding() = default;

  //! Instance extension that enables the graphics API, e.g. XR_KHR_D3D11_enable.
  virtual const char* RequiredExtension() const = 0;
  //! Entry for the XrSessionCreateInfo next chain. Valid once the device is set.
  virtual const XrBaseInStructure* SessionBinding() const = 0;
  //! Picks one of the runtime's formats, or returns 0 when none is usable.
  virtual int64_t ChooseSwapchainFormat(const std::vector<int64_t>& supported) const = 0;
};

} // namespace KODI::WINDOWING::OPENXR

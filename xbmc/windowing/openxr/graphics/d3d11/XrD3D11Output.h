/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/graphics/d3d11/XrGraphicsBindingD3D11.h"
#include "windowing/openxr/output/XrOutput.h"

namespace KODI::WINDOWING::OPENXR
{

//! The D3D11 part of CXrOutput: adapter selection, image textures and time conversion.
class CXrD3D11Output : public CXrOutput
{
public:
  //! Creates the instance and returns the adapter the runtime requires. False if no runtime.
  bool Initialize(LUID& adapterLuid);
  bool CreateSession(ID3D11Device* device);

  /*!
   * \brief Creates the session again after it was lost, and the instance first if that was lost.
   * \param adapterLuid The adapter \p device was created on.
   * \return False when the runtime is not back, or requires another adapter.
   */
  bool Recover(ID3D11Device* device, const LUID& adapterLuid);

  //! Acquires the texture of a layer's eye to render into; see CXrOutput::AcquireImage().
  bool AcquireImage(XrLayerKind kind,
                    int eye,
                    int width,
                    int height,
                    ID3D11Texture2D*& texture,
                    DXGI_FORMAT& viewFormat);

protected:
  IXrGraphicsBinding& GetBinding() override { return m_binding; }
  XrResult QueryGraphicsRequirements() override;
  std::vector<std::string> OptionalExtensions() const override;
  void OnInstanceCreated() override;
  bool ConvertToHostCounter(XrTime time, int64_t& counter) const override;

private:
  CXrGraphicsBindingD3D11 m_binding;
  XrGraphicsRequirementsD3D11KHR m_requirements = XrStruct<XrGraphicsRequirementsD3D11KHR>(XR_TYPE_GRAPHICS_REQUIREMENTS_D3D11_KHR);
  PFN_xrConvertTimeToWin32PerformanceCounterKHR m_convertTime{nullptr};
};

} // namespace KODI::WINDOWING::OPENXR

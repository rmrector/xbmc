/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/core/IXrApi.h"

namespace KODI::WINDOWING::OPENXR
{

/*!
 * \brief Owns an XrSwapchain and tracks its acquire/release state.
 *
 * Must be destroyed before the session that created it.
 */
class CXrSwapchain
{
public:
  explicit CXrSwapchain(IXrApi& api) : m_api(api) {}
  ~CXrSwapchain() { Destroy(); }
  CXrSwapchain(const CXrSwapchain&) = delete;
  CXrSwapchain& operator=(const CXrSwapchain&) = delete;

  XrResult Create(XrSession session, const XrSwapchainCreateInfo& createInfo);
  //! Releases a pending image, then destroys the swapchain.
  void Destroy();

  //! Acquires the next image and waits until it can be written.
  XrResult Acquire(uint32_t& index);
  //! Does nothing when no image is acquired.
  XrResult Release();

  //! Forgets the handle without calling the runtime, for when the session already destroyed it.
  void Abandon()
  {
    m_swapchain = XR_NULL_HANDLE;
    m_acquired = false;
  }

  XrSwapchain Get() const { return m_swapchain; }
  bool IsAcquired() const { return m_acquired; }

private:
  IXrApi& m_api;
  XrSwapchain m_swapchain{XR_NULL_HANDLE};
  bool m_acquired{false};
};

} // namespace KODI::WINDOWING::OPENXR

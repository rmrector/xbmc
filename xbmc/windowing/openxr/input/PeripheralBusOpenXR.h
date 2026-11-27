/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "peripherals/bus/PeripheralBus.h"
#include "threads/CriticalSection.h"
#include "windowing/openxr/input/XrInputBindings.h"

#include <string>

namespace PERIPHERALS
{

/*!
 * \brief A virtual gamepad that exists while an OpenXR session provides controller input.
 *
 * The device is added and removed with SetActive() and fed with Update(). Buttons and axes are
 * driver-indexed as described in XrGamepadDriver.h, and map to the default controller profile.
 */
class CPeripheralBusOpenXR : public CPeripheralBus
{
public:
  explicit CPeripheralBusOpenXR(CPeripherals& manager);
  ~CPeripheralBusOpenXR() override = default;

  // implementation of CPeripheralBus
  bool InitializeProperties(CPeripheral& peripheral) override;
  bool InitializeButtonMap(const CPeripheral& peripheral,
                           KODI::JOYSTICK::IButtonMap& buttonMap) const override;
  void Initialise() override;

  //! Adds or removes the joystick. Removing releases anything still held.
  void SetActive(bool active);

  //! Delivers the changes since the last Update() to the joystick as one input frame.
  void Update(const KODI::WINDOWING::OPENXR::XrGamepadState& state);

protected:
  // implementation of CPeripheralBus
  bool PerformDeviceScan(PeripheralScanResults& results) override;

private:
  bool m_active{false};
  KODI::WINDOWING::OPENXR::XrGamepadState m_lastState;
  mutable CCriticalSection m_critSectionState;
};

} // namespace PERIPHERALS

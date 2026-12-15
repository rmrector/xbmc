/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/input/PeripheralBusOpenXR.h"

#include "games/controllers/ControllerIDs.h"
#include "input/joysticks/DriverPrimitive.h"
#include "input/joysticks/JoystickTypes.h"
#include "input/joysticks/interfaces/IButtonMap.h"
#include "peripherals/devices/PeripheralJoystick.h"
#include "utils/log.h"
#include "windowing/openxr/input/XrGamepadDriver.h"

#include <array>
#include <mutex>

using namespace KODI;
using namespace KODI::WINDOWING::OPENXR;
using namespace PERIPHERALS;

namespace
{
constexpr const char* JOYSTICK_PROVIDER_OPENXR = "openxr";
constexpr const char* DEVICE_LOCATION = "openxr/gamepad";
constexpr const char* DEVICE_NAME = "OpenXR controllers";

JOYSTICK::CDriverPrimitive Semiaxis(unsigned int axis, JOYSTICK::SEMIAXIS_DIRECTION direction)
{
  return {axis, 0, direction, 1};
}

void MapStick(JOYSTICK::IButtonMap& buttonMap,
              const char* feature,
              unsigned int x,
              unsigned int y)
{
  using Direction = JOYSTICK::ANALOG_STICK_DIRECTION;
  using Semi = JOYSTICK::SEMIAXIS_DIRECTION;
  buttonMap.AddAnalogStick(feature, Direction::UP, Semiaxis(y, Semi::POSITIVE));
  buttonMap.AddAnalogStick(feature, Direction::DOWN, Semiaxis(y, Semi::NEGATIVE));
  buttonMap.AddAnalogStick(feature, Direction::LEFT, Semiaxis(x, Semi::NEGATIVE));
  buttonMap.AddAnalogStick(feature, Direction::RIGHT, Semiaxis(x, Semi::POSITIVE));
}
} // namespace

CPeripheralBusOpenXR::CPeripheralBusOpenXR(CPeripherals& manager)
  : CPeripheralBus("PeripBusOpenXR", manager, PERIPHERAL_BUS_OPENXR)
{
  m_bNeedsPolling = false;
}

void CPeripheralBusOpenXR::Initialise()
{
  CPeripheralBus::Initialise();
  TriggerDeviceScan();
}

bool CPeripheralBusOpenXR::InitializeProperties(CPeripheral& peripheral)
{
  if (!CPeripheralBus::InitializeProperties(peripheral))
    return false;

  if (peripheral.Type() != PERIPHERAL_JOYSTICK)
    return false;

  auto& joystick = static_cast<CPeripheralJoystick&>(peripheral);
  joystick.SetProvider(JOYSTICK_PROVIDER_OPENXR);
  joystick.SetButtonCount(XR_DRIVER_BUTTON_COUNT);
  joystick.SetAxisCount(XR_DRIVER_AXIS_COUNT);
  return true;
}

bool CPeripheralBusOpenXR::InitializeButtonMap(const CPeripheral& peripheral,
                                               JOYSTICK::IButtonMap& buttonMap) const
{
  if (buttonMap.ControllerID() != GAME::DEFAULT_CONTROLLER_ID)
    return false;

  using Semi = JOYSTICK::SEMIAXIS_DIRECTION;
  const auto actions = GetInputActions();
  for (size_t i = 0; i < actions.size(); ++i)
  {
    const size_t index = GetTypeIndex(i);
    switch (actions[i].type)
    {
      case XR_ACTION_TYPE_BOOLEAN_INPUT:
        buttonMap.AddScalar(actions[i].feature,
                            {JOYSTICK::PRIMITIVE_TYPE::BUTTON, static_cast<unsigned int>(index)});
        break;
      case XR_ACTION_TYPE_FLOAT_INPUT:
        buttonMap.AddScalar(actions[i].feature, Semiaxis(GetTriggerAxis(index), Semi::POSITIVE));
        break;
      case XR_ACTION_TYPE_VECTOR2F_INPUT:
        MapStick(buttonMap, actions[i].feature, GetStickAxisX(index), GetStickAxisY(index));
        break;
      default:
        break;
    }
  }

  buttonMap.SaveButtonMap();
  return true;
}

bool CPeripheralBusOpenXR::PerformDeviceScan(PeripheralScanResults& results)
{
  {
    std::unique_lock lock(m_critSectionState);
    if (!m_active)
      return true;
  }

  PeripheralScanResult result(Type());
  result.m_type = PERIPHERAL_JOYSTICK;
  result.m_strDeviceName = DEVICE_NAME;
  result.m_strLocation = DEVICE_LOCATION;
  result.m_iVendorId = 0;
  result.m_iProductId = 0;
  result.m_mappedType = PERIPHERAL_JOYSTICK;
  result.m_mappedBusType = Type();
  result.m_iSequence = 0;
  results.m_results.push_back(result);
  return true;
}

void CPeripheralBusOpenXR::SetActive(bool active)
{
  {
    std::unique_lock lock(m_critSectionState);
    if (m_active == active)
      return;
    m_active = active;
  }

  CLog::Log(LOGINFO, "OpenXR input: virtual gamepad {}", active ? "added" : "removed");

  if (!active)
    Update({});

  TriggerDeviceScan();
}

void CPeripheralBusOpenXR::Update(const XrGamepadState& state)
{
  XrDriverChanges changes;
  {
    std::unique_lock lock(m_critSectionState);
    changes = GetDriverChanges(m_lastState, state);
    m_lastState = state;
  }

  const PeripheralPtr device = GetPeripheral(DEVICE_LOCATION);
  if (!device || device->Type() != PERIPHERAL_JOYSTICK || changes.Empty())
    return;

  auto* joystick = static_cast<CPeripheralJoystick*>(device.get());
  for (const auto& [index, pressed] : changes.buttons)
    joystick->OnButtonMotion(index, pressed);
  for (const auto& [index, position] : changes.axes)
    joystick->OnAxisMotion(index, position);
  joystick->OnInputFrame();
}

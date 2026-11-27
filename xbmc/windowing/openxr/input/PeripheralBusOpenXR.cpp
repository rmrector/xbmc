/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/input/PeripheralBusOpenXR.h"

#include "games/controllers/ControllerIDs.h"
#include "games/controllers/DefaultController.h"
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

const std::array<const char*, XR_GAMEPAD_BUTTON_COUNT> BUTTON_FEATURES{
    GAME::CDefaultController::FEATURE_A,
    GAME::CDefaultController::FEATURE_B,
    GAME::CDefaultController::FEATURE_X,
    GAME::CDefaultController::FEATURE_Y,
    GAME::CDefaultController::FEATURE_START,
    GAME::CDefaultController::FEATURE_BACK,
    GAME::CDefaultController::FEATURE_UP,
    GAME::CDefaultController::FEATURE_DOWN,
    GAME::CDefaultController::FEATURE_LEFT,
    GAME::CDefaultController::FEATURE_RIGHT,
    GAME::CDefaultController::FEATURE_LEFT_BUMPER,
    GAME::CDefaultController::FEATURE_RIGHT_BUMPER,
    GAME::CDefaultController::FEATURE_LEFT_THUMB,
    GAME::CDefaultController::FEATURE_RIGHT_THUMB,
};

JOYSTICK::CDriverPrimitive Semiaxis(XrDriverAxis axis, JOYSTICK::SEMIAXIS_DIRECTION direction)
{
  return {static_cast<unsigned int>(axis), 0, direction, 1};
}

void MapStick(JOYSTICK::IButtonMap& buttonMap,
              const char* feature,
              XrDriverAxis x,
              XrDriverAxis y)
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

  for (unsigned int i = 0; i < XR_DRIVER_BUTTON_COUNT; ++i)
    buttonMap.AddScalar(BUTTON_FEATURES[i], {JOYSTICK::PRIMITIVE_TYPE::BUTTON, i});

  using Semi = JOYSTICK::SEMIAXIS_DIRECTION;
  buttonMap.AddScalar(GAME::CDefaultController::FEATURE_LEFT_TRIGGER,
                      Semiaxis(XrDriverAxis::TriggerLeft, Semi::POSITIVE));
  buttonMap.AddScalar(GAME::CDefaultController::FEATURE_RIGHT_TRIGGER,
                      Semiaxis(XrDriverAxis::TriggerRight, Semi::POSITIVE));
  MapStick(buttonMap, GAME::CDefaultController::FEATURE_LEFT_STICK, XrDriverAxis::StickLeftX,
           XrDriverAxis::StickLeftY);
  MapStick(buttonMap, GAME::CDefaultController::FEATURE_RIGHT_STICK, XrDriverAxis::StickRightX,
           XrDriverAxis::StickRightY);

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

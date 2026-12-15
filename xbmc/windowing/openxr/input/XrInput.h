/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "windowing/openxr/core/IXrApi.h"
#include "windowing/openxr/input/XrBindingsFile.h"
#include "windowing/openxr/input/XrHaptics.h"
#include "windowing/openxr/input/XrInputBindings.h"

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace KODI::WINDOWING::OPENXR
{

//! Controller poses, each with its own action. They are not gamepad inputs.
enum class XrPose : size_t
{
  LEFT_GRIP,
  RIGHT_GRIP,
  LEFT_AIM,
  RIGHT_AIM,
  Count,
};

/*!
 * \brief The gamepad-style action set of a session and the log of what it ends up bound to.
 *
 * The runtime picks the interaction profile, so the log is how a device's profile and bindings
 * are confirmed.
 */
class CXrInput
{
public:
  CXrInput(IXrApi& api, XrInstance instance, XrSession session);
  ~CXrInput();
  CXrInput(const CXrInput&) = delete;
  CXrInput& operator=(const CXrInput&) = delete;

  /*!
   * \brief Creates the actions, suggests bindings and attaches the set to the session.
   * \param enabledExtensions Extensions enabled on the instance; profiles that need another one
   *        are skipped.
   * \param profiles The suggested bindings. A user profile the runtime rejects is replaced by
   *        its system fallback.
   * \return False when the set could not be attached.
   */
  bool Initialize(const std::vector<std::string>& enabledExtensions,
                  const std::vector<XrProfileChoice>& profiles);

  //! Syncs the actions. Only meaningful while the session is focused.
  void Sync();

  /*!
   * \brief Reads the state of every action as of the last Sync().
   * \return The state; all released and centered when the set is not attached.
   */
  XrGamepadState ReadState() const;

  /*!
   * \brief The space of a controller pose, or XR_NULL_HANDLE when it could not be created.
   *
   * Located only after Sync() while the controller is tracked.
   */
  XrSpace GetPoseSpace(XrPose pose) const { return m_poseSpaces[static_cast<size_t>(pose)]; }

  /*!
   * \brief Vibrates a controller.
   * \return False when the set is not attached, the controller has no vibration bound, or the
   *         runtime refused (it does while the session is not focused).
   */
  bool Pulse(XrHand hand, const XrHapticPulse& pulse);

  /*!
   * \brief Logs the active profile of each user path and what every action is bound to.
   *
   * The runtime reports profile changes in bursts, so nothing is logged when the result is the
   * same as the last one.
   *
   * \return True when something was logged.
   */
  bool LogBindings();

private:
  std::string PathToString(XrPath path) const;
  void DescribeActionSources(std::vector<std::string>& lines) const;

  IXrApi& m_api;
  XrInstance m_instance;
  XrSession m_session;
  XrActionSet m_actionSet{XR_NULL_HANDLE};
  std::array<XrSpace, static_cast<size_t>(XrPose::Count)> m_poseSpaces{};
  //! Indexed by XrHand.
  std::array<XrAction, 2> m_hapticActions{};
  std::vector<std::pair<std::string, XrAction>> m_actions;
  bool m_attached{false};
  std::string m_lastLogged;
};

} // namespace KODI::WINDOWING::OPENXR

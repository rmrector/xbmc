/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/input/XrInput.h"

#include "utils/log.h"
#include "windowing/openxr/input/XrInputBindings.h"

#include <algorithm>
#include <array>
#include <cstring>

using namespace KODI::WINDOWING::OPENXR;

namespace
{
constexpr std::array USER_PATHS{"/user/hand/left", "/user/hand/right", "/user/head",
                                "/user/gamepad"};

struct PoseAction
{
  const char* name;
  const char* localizedName;
  const char* path;
};

// In the order of XrPose.
constexpr std::array POSE_ACTIONS{
    PoseAction{"left_grip_pose", "Left controller grip", "/user/hand/left/input/grip/pose"},
    PoseAction{"right_grip_pose", "Right controller grip", "/user/hand/right/input/grip/pose"},
    PoseAction{"left_aim_pose", "Left controller aim", "/user/hand/left/input/aim/pose"},
    PoseAction{"right_aim_pose", "Right controller aim", "/user/hand/right/input/aim/pose"},
};
static_assert(POSE_ACTIONS.size() == static_cast<size_t>(XrPose::Count));

// In the order of XrHand.
constexpr std::array HAPTIC_ACTIONS{
    PoseAction{"left_haptic", "Left controller vibration", "/user/hand/left/output/haptic"},
    PoseAction{"right_haptic", "Right controller vibration", "/user/hand/right/output/haptic"},
};

void CopyString(char* destination, size_t capacity, const char* source)
{
  std::strncpy(destination, source, capacity - 1);
  destination[capacity - 1] = '\0';
}
} // namespace

CXrInput::CXrInput(IXrApi& api, XrInstance instance, XrSession session)
  : m_api(api), m_instance(instance), m_session(session)
{
}

CXrInput::~CXrInput()
{
  for (const XrSpace space : m_poseSpaces)
  {
    if (space != XR_NULL_HANDLE)
      m_api.DestroySpace(space);
  }
  if (m_actionSet != XR_NULL_HANDLE)
    m_api.DestroyActionSet(m_actionSet);
}

bool CXrInput::Initialize(const std::vector<std::string>& enabledExtensions,
                          const std::vector<XrProfileChoice>& profiles)
{
  XrActionSetCreateInfo setInfo = XrStruct<XrActionSetCreateInfo>(XR_TYPE_ACTION_SET_CREATE_INFO);
  CopyString(setInfo.actionSetName, XR_MAX_ACTION_SET_NAME_SIZE, "kodi_gamepad");
  CopyString(setInfo.localizedActionSetName, XR_MAX_LOCALIZED_ACTION_SET_NAME_SIZE, "Kodi");
  XrResult result = m_api.CreateActionSet(m_instance, &setInfo, &m_actionSet);
  if (XR_FAILED(result))
  {
    CLog::Log(LOGERROR, "OpenXR input: unable to create the action set ({})",
              static_cast<int>(result));
    m_actionSet = XR_NULL_HANDLE;
    return false;
  }

  for (const XrInputAction& action : GetInputActions())
  {
    XrActionCreateInfo info = XrStruct<XrActionCreateInfo>(XR_TYPE_ACTION_CREATE_INFO);
    CopyString(info.actionName, XR_MAX_ACTION_NAME_SIZE, action.feature);
    CopyString(info.localizedActionName, XR_MAX_LOCALIZED_ACTION_NAME_SIZE, action.feature);
    info.actionType = action.type;

    XrAction handle{XR_NULL_HANDLE};
    result = m_api.CreateAction(m_actionSet, &info, &handle);
    if (XR_FAILED(result))
    {
      CLog::Log(LOGERROR, "OpenXR input: unable to create action {} ({})", action.feature,
                static_cast<int>(result));
      return false;
    }
    m_actions.emplace_back(action.feature, handle);
  }

  // Not part of GetInputActions(): they are not gamepad inputs. Kept last so the table's indexes
  // into m_actions stay valid.
  std::array<XrAction, POSE_ACTIONS.size()> poseActions{};
  for (size_t i = 0; i < POSE_ACTIONS.size(); ++i)
  {
    XrActionCreateInfo poseInfo = XrStruct<XrActionCreateInfo>(XR_TYPE_ACTION_CREATE_INFO);
    CopyString(poseInfo.actionName, XR_MAX_ACTION_NAME_SIZE, POSE_ACTIONS[i].name);
    CopyString(poseInfo.localizedActionName, XR_MAX_LOCALIZED_ACTION_NAME_SIZE,
               POSE_ACTIONS[i].localizedName);
    poseInfo.actionType = XR_ACTION_TYPE_POSE_INPUT;
    result = m_api.CreateAction(m_actionSet, &poseInfo, &poseActions[i]);
    if (XR_FAILED(result))
    {
      CLog::Log(LOGERROR, "OpenXR input: unable to create action {} ({})", POSE_ACTIONS[i].name,
                static_cast<int>(result));
      return false;
    }
    m_actions.emplace_back(POSE_ACTIONS[i].name, poseActions[i]);
  }

  for (size_t i = 0; i < HAPTIC_ACTIONS.size(); ++i)
  {
    XrActionCreateInfo hapticInfo = XrStruct<XrActionCreateInfo>(XR_TYPE_ACTION_CREATE_INFO);
    CopyString(hapticInfo.actionName, XR_MAX_ACTION_NAME_SIZE, HAPTIC_ACTIONS[i].name);
    CopyString(hapticInfo.localizedActionName, XR_MAX_LOCALIZED_ACTION_NAME_SIZE,
               HAPTIC_ACTIONS[i].localizedName);
    hapticInfo.actionType = XR_ACTION_TYPE_VIBRATION_OUTPUT;
    result = m_api.CreateAction(m_actionSet, &hapticInfo, &m_hapticActions[i]);
    if (XR_FAILED(result))
    {
      CLog::Log(LOGERROR, "OpenXR input: unable to create action {} ({})", HAPTIC_ACTIONS[i].name,
                static_cast<int>(result));
      m_hapticActions[i] = XR_NULL_HANDLE;
      return false;
    }
    m_actions.emplace_back(HAPTIC_ACTIONS[i].name, m_hapticActions[i]);
  }

  const auto findAction = [this](const std::string& name) -> XrAction
  {
    const auto it = std::ranges::find(m_actions, name, &std::pair<std::string, XrAction>::first);
    return it != m_actions.end() ? it->second : XR_NULL_HANDLE;
  };

  const auto suggest = [&](const XrBindingProfile& profile) -> XrResult
  {
    XrPath profilePath{XR_NULL_PATH};
    if (XR_FAILED(m_api.StringToPath(m_instance, profile.path.c_str(), &profilePath)))
      return XR_ERROR_PATH_FORMAT_INVALID;

    std::vector<XrActionSuggestedBinding> bindings;
    for (const XrBinding& binding : profile.bindings)
    {
      XrActionSuggestedBinding suggested{};
      suggested.action = findAction(binding.target);
      if (suggested.action == XR_NULL_HANDLE ||
          XR_FAILED(m_api.StringToPath(m_instance, binding.path.c_str(), &suggested.binding)))
        continue;
      bindings.push_back(suggested);
    }

    for (size_t i = 0; i < POSE_ACTIONS.size(); ++i)
    {
      XrActionSuggestedBinding pose{};
      pose.action = poseActions[i];
      if (XR_SUCCEEDED(m_api.StringToPath(m_instance, POSE_ACTIONS[i].path, &pose.binding)))
        bindings.push_back(pose);
    }

    for (size_t i = 0; i < HAPTIC_ACTIONS.size(); ++i)
    {
      XrActionSuggestedBinding haptic{};
      haptic.action = m_hapticActions[i];
      if (XR_SUCCEEDED(m_api.StringToPath(m_instance, HAPTIC_ACTIONS[i].path, &haptic.binding)))
        bindings.push_back(haptic);
    }

    XrInteractionProfileSuggestedBinding suggestion = XrStruct<XrInteractionProfileSuggestedBinding>(XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING);
    suggestion.interactionProfile = profilePath;
    suggestion.countSuggestedBindings = static_cast<uint32_t>(bindings.size());
    suggestion.suggestedBindings = bindings.data();
    const XrResult suggested = m_api.SuggestInteractionProfileBindings(m_instance, &suggestion);
    CLog::Log(suggested == XR_SUCCESS ? LOGINFO : LOGWARNING,
              "OpenXR input: suggested {} bindings for {} (result {})", bindings.size(),
              profile.path, static_cast<int>(suggested));
    return suggested;
  };

  const auto supported = [&enabledExtensions](const XrBindingProfile& profile)
  {
    for (const std::string& extension : profile.extensions)
    {
      if (std::ranges::find(enabledExtensions, extension) == enabledExtensions.end())
      {
        CLog::Log(LOGINFO, "OpenXR input: {} skipped, {} is not enabled", profile.path, extension);
        return false;
      }
    }
    return true;
  };

  for (const XrProfileChoice& choice : profiles)
  {
    if (choice.primary.disabled)
    {
      CLog::Log(LOGINFO, "OpenXR input: {} is disabled", choice.primary.path);
      continue;
    }

    const bool usePrimary = supported(choice.primary);
    if (usePrimary && XR_SUCCEEDED(suggest(choice.primary)))
      continue;

    if (choice.fallback && supported(*choice.fallback))
    {
      CLog::Log(LOGWARNING, "OpenXR input: using the system bindings for {}", choice.fallback->path);
      suggest(*choice.fallback);
    }
  }

  XrSessionActionSetsAttachInfo attachInfo = XrStruct<XrSessionActionSetsAttachInfo>(XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO);
  attachInfo.countActionSets = 1;
  attachInfo.actionSets = &m_actionSet;
  result = m_api.AttachSessionActionSets(m_session, &attachInfo);
  if (XR_FAILED(result))
  {
    CLog::Log(LOGERROR, "OpenXR input: unable to attach the action set ({})",
              static_cast<int>(result));
    return false;
  }

  m_attached = true;

  for (size_t i = 0; i < POSE_ACTIONS.size(); ++i)
  {
    XrActionSpaceCreateInfo spaceInfo = XrStruct<XrActionSpaceCreateInfo>(XR_TYPE_ACTION_SPACE_CREATE_INFO);
    spaceInfo.action = poseActions[i];
    spaceInfo.poseInActionSpace.orientation.w = 1.0f;
    result = m_api.CreateActionSpace(m_session, &spaceInfo, &m_poseSpaces[i]);
    if (XR_FAILED(result))
    {
      CLog::Log(LOGWARNING, "OpenXR input: unable to create the space of {} ({})",
                POSE_ACTIONS[i].name, static_cast<int>(result));
      m_poseSpaces[i] = XR_NULL_HANDLE;
    }
  }

  CLog::Log(LOGINFO, "OpenXR input: {} actions attached", m_actions.size());
  return true;
}

void CXrInput::Sync()
{
  if (!m_attached)
    return;

  XrActiveActionSet active{m_actionSet, XR_NULL_PATH};
  XrActionsSyncInfo syncInfo = XrStruct<XrActionsSyncInfo>(XR_TYPE_ACTIONS_SYNC_INFO);
  syncInfo.countActiveActionSets = 1;
  syncInfo.activeActionSets = &active;
  m_api.SyncActions(m_session, &syncInfo);
}

XrGamepadState CXrInput::ReadState() const
{
  XrGamepadState state;
  if (!m_attached)
    return state;

  const auto actions = GetInputActions();
  for (size_t i = 0; i < actions.size(); ++i)
  {
    const XrInputAction& action = actions[i];
    const size_t slot = GetTypeIndex(i);
    XrActionStateGetInfo info = XrStruct<XrActionStateGetInfo>(XR_TYPE_ACTION_STATE_GET_INFO);
    info.action = m_actions[i].second;

    switch (action.type)
    {
      case XR_ACTION_TYPE_BOOLEAN_INPUT:
      {
        XrActionStateBoolean value = XrStruct<XrActionStateBoolean>(XR_TYPE_ACTION_STATE_BOOLEAN);
        if (XR_SUCCEEDED(m_api.GetActionStateBoolean(m_session, &info, &value)) && value.isActive)
          state.buttons[slot] = value.currentState == XR_TRUE;
        break;
      }
      case XR_ACTION_TYPE_FLOAT_INPUT:
      {
        XrActionStateFloat value = XrStruct<XrActionStateFloat>(XR_TYPE_ACTION_STATE_FLOAT);
        if (XR_SUCCEEDED(m_api.GetActionStateFloat(m_session, &info, &value)) && value.isActive)
          state.triggers[slot] = std::clamp(value.currentState, 0.0f, 1.0f);
        break;
      }
      case XR_ACTION_TYPE_VECTOR2F_INPUT:
      {
        XrActionStateVector2f value = XrStruct<XrActionStateVector2f>(XR_TYPE_ACTION_STATE_VECTOR2F);
        if (XR_SUCCEEDED(m_api.GetActionStateVector2f(m_session, &info, &value)) && value.isActive)
          state.sticks[slot] = {std::clamp(value.currentState.x, -1.0f, 1.0f),
                                       std::clamp(value.currentState.y, -1.0f, 1.0f)};
        break;
      }
      default:
        break;
    }
  }
  return state;
}

bool CXrInput::Pulse(XrHand hand, const XrHapticPulse& pulse)
{
  const XrAction action = m_hapticActions[static_cast<size_t>(hand)];
  if (!m_attached || action == XR_NULL_HANDLE)
    return false;

  XrHapticActionInfo info = XrStruct<XrHapticActionInfo>(XR_TYPE_HAPTIC_ACTION_INFO);
  info.action = action;

  XrHapticVibration vibration = XrStruct<XrHapticVibration>(XR_TYPE_HAPTIC_VIBRATION);
  vibration.amplitude = std::clamp(pulse.amplitude, 0.0f, 1.0f);
  vibration.duration = pulse.durationNs;
  vibration.frequency = XR_FREQUENCY_UNSPECIFIED;
  return XR_SUCCEEDED(m_api.ApplyHapticFeedback(
      m_session, &info, reinterpret_cast<const XrHapticBaseHeader*>(&vibration)));
}

std::string CXrInput::PathToString(XrPath path) const
{
  uint32_t count = 0;
  if (XR_FAILED(m_api.PathToString(m_instance, path, 0, &count, nullptr)) || count == 0)
    return {};

  std::string text(count, '\0');
  if (XR_FAILED(m_api.PathToString(m_instance, path, count, &count, text.data())))
    return {};
  text.resize(count > 0 ? count - 1 : 0);
  return text;
}

bool CXrInput::LogBindings()
{
  if (!m_attached)
    return false;

  std::vector<std::string> lines;
  for (const char* userPath : USER_PATHS)
  {
    XrPath path{XR_NULL_PATH};
    XrInteractionProfileState state = XrStruct<XrInteractionProfileState>(XR_TYPE_INTERACTION_PROFILE_STATE);
    if (XR_FAILED(m_api.StringToPath(m_instance, userPath, &path)) ||
        XR_FAILED(m_api.GetCurrentInteractionProfile(m_session, path, &state)) ||
        state.interactionProfile == XR_NULL_PATH)
      continue;

    lines.push_back(std::string(userPath) + " uses " + PathToString(state.interactionProfile));
  }

  // Before a profile is active the runtime reports the suggested bindings of every profile.
  if (lines.empty())
    lines.emplace_back("no active interaction profile");
  else
    DescribeActionSources(lines);

  std::string snapshot;
  for (const std::string& line : lines)
    snapshot += line + '\n';
  if (snapshot == m_lastLogged)
    return false;
  m_lastLogged = std::move(snapshot);

  for (const std::string& line : lines)
    CLog::Log(LOGINFO, "OpenXR input: {}", line);
  return true;
}

void CXrInput::DescribeActionSources(std::vector<std::string>& lines) const
{
  for (const auto& [name, action] : m_actions)
  {
    XrBoundSourcesForActionEnumerateInfo info = XrStruct<XrBoundSourcesForActionEnumerateInfo>(XR_TYPE_BOUND_SOURCES_FOR_ACTION_ENUMERATE_INFO);
    info.action = action;

    uint32_t count = 0;
    std::vector<XrPath> sources;
    if (XR_SUCCEEDED(m_api.EnumerateBoundSourcesForAction(m_session, &info, 0, &count, nullptr)) &&
        count > 0)
    {
      sources.resize(count);
      if (XR_FAILED(
              m_api.EnumerateBoundSourcesForAction(m_session, &info, count, &count, sources.data())))
        sources.clear();
    }

    if (sources.empty())
    {
      lines.push_back("action " + name + " is not bound");
      continue;
    }

    for (const XrPath source : sources)
    {
      XrInputSourceLocalizedNameGetInfo nameInfo = XrStruct<XrInputSourceLocalizedNameGetInfo>(XR_TYPE_INPUT_SOURCE_LOCALIZED_NAME_GET_INFO);
      nameInfo.sourcePath = source;
      nameInfo.whichComponents = XR_INPUT_SOURCE_LOCALIZED_NAME_USER_PATH_BIT |
                                 XR_INPUT_SOURCE_LOCALIZED_NAME_INTERACTION_PROFILE_BIT |
                                 XR_INPUT_SOURCE_LOCALIZED_NAME_COMPONENT_BIT;

      std::string localized;
      uint32_t nameCount = 0;
      if (XR_SUCCEEDED(m_api.GetInputSourceLocalizedName(m_session, &nameInfo, 0, &nameCount,
                                                         nullptr)) &&
          nameCount > 0)
      {
        localized.resize(nameCount);
        if (XR_SUCCEEDED(m_api.GetInputSourceLocalizedName(m_session, &nameInfo, nameCount,
                                                           &nameCount, localized.data())))
          localized.resize(nameCount - 1);
        else
          localized.clear();
      }

      lines.push_back("action " + name + " bound to " + PathToString(source) + " (" + localized +
                      ")");
    }
  }
}

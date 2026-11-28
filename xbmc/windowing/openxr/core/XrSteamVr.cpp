/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "windowing/openxr/core/XrSteamVr.h"

#include "utils/JSONVariantParser.h"
#include "utils/Variant.h"
#include "utils/log.h"

#include <array>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string_view>
#include <thread>
#include <vector>

#if defined(TARGET_WINDOWS)
#include <windows.h>
#else
#include <sys/utsname.h>
#endif
#if !defined(TARGET_WINDOWS) && !defined(TARGET_ANDROID)
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace KODI::WINDOWING::OPENXR::STEAMVR
{

namespace
{
namespace fs = std::filesystem;

// Present when Steam started Kodi; SteamVR would file the vrcmd call under Kodi.
constexpr std::array<std::string_view, 3> STEAM_VARIABLES = {"SteamAppId", "SteamGameId",
                                                              "SteamOverlayGameId"};

fs::path ActiveRuntimeJson()
{
  if (const char* env = std::getenv("XR_RUNTIME_JSON"))
    return env;

#if defined(TARGET_WINDOWS)
  char value[MAX_PATH]{};
  DWORD size = sizeof(value);
  if (RegGetValueA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Khronos\\OpenXR\\1", "ActiveRuntime",
                   RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, nullptr, value, &size) == ERROR_SUCCESS)
    return value;
  return {};
#else
  // The loader's order: user config, XDG_CONFIG_DIRS, /etc; the architecture's file first.
  std::vector<fs::path> directories;
  const char* config = std::getenv("XDG_CONFIG_HOME");
  const char* home = std::getenv("HOME");
  if (config && *config)
    directories.emplace_back(config);
  else if (home && *home)
    directories.emplace_back(fs::path(home) / ".config");

  const char* dirs = std::getenv("XDG_CONFIG_DIRS");
  std::stringstream list(dirs && *dirs ? dirs : "/etc/xdg");
  for (std::string entry; std::getline(list, entry, ':');)
  {
    if (!entry.empty())
      directories.emplace_back(entry);
  }
  directories.emplace_back("/etc");

  utsname name{};
  const std::string arch = uname(&name) == 0 ? name.machine : std::string();

  std::error_code ec;
  for (const auto& directory : directories)
  {
    if (!arch.empty())
    {
      const fs::path path = directory / "openxr/1" / ("active_runtime." + arch + ".json");
      if (fs::exists(path, ec))
        return path;
    }
    const fs::path path = directory / "openxr/1/active_runtime.json";
    if (fs::exists(path, ec))
      return path;
  }
  return {};
#endif
}

fs::path RuntimeLibrary(const fs::path& json)
{
  std::ifstream file(json);
  if (!file)
  {
    CLog::Log(LOGWARNING, "OpenXR: unable to read the runtime file {}", json.string());
    return {};
  }
  std::stringstream text;
  text << file.rdbuf();

  CVariant data;
  if (!CJSONVariantParser::Parse(text.str(), data) || !data.isObject() ||
      !data.isMember("runtime") || !data["runtime"].isMember("library_path"))
  {
    CLog::Log(LOGWARNING, "OpenXR: no runtime library_path in {}", json.string());
    return {};
  }

  fs::path library = data["runtime"]["library_path"].asString();
  if (library.is_relative())
  {
    // A relative path is relative to the manifest itself, not to a symlink that points at it.
    std::error_code ec;
    const fs::path real = fs::canonical(json, ec);
    library = (ec ? json : real).parent_path() / library;
  }

  // vrcmd sits beside the real library, which may be reached through a symlink.
  std::error_code ec;
  const fs::path real = fs::canonical(library, ec);
  return ec ? library : real;
}

fs::path FindVrcmd()
{
  const fs::path json = ActiveRuntimeJson();
  if (json.empty())
  {
    CLog::Log(LOGWARNING, "OpenXR: no active runtime file found, cannot locate vrcmd");
    return {};
  }

  const fs::path library = RuntimeLibrary(json);
  const auto candidates = VrcmdCandidates(library);
  std::error_code ec;
  for (const auto& candidate : candidates)
  {
    if (fs::exists(candidate, ec))
      return candidate;
  }

  CLog::Log(LOGWARNING, "OpenXR: vrcmd not found (runtime file {}, library {}, first candidate {})",
            json.string(), library.string(),
            candidates.empty() ? std::string() : candidates.front().string());
  return {};
}

#if !defined(TARGET_WINDOWS) && !defined(TARGET_ANDROID)
bool IsSteamVariable(std::string_view entry)
{
  for (const auto name : STEAM_VARIABLES)
  {
    if (entry.size() > name.size() && entry.compare(0, name.size(), name) == 0 &&
        entry[name.size()] == '=')
      return true;
  }
  return false;
}
#endif
} // namespace

bool IsSteamVrRuntime(const std::string& runtimeName)
{
  return runtimeName.rfind("SteamVR", 0) == 0;
}

std::vector<fs::path> VrcmdCandidates(const fs::path& libraryPath)
{
  if (libraryPath.empty())
    return {};

#if defined(TARGET_WINDOWS)
  const char* name = "vrcmd.exe";
#else
  const char* name = "vrcmd";
#endif
  const fs::path directory = libraryPath.parent_path();
  return {directory / name, directory / "win64" / name};
}

bool HideDashboard()
{
  const fs::path vrcmd = FindVrcmd();
  if (vrcmd.empty())
    return false;

#if defined(TARGET_WINDOWS)
  // Environment block: NAME=value strings, each ended by NUL, the block by an extra NUL.
  std::wstring environment;
  LPWCH block = GetEnvironmentStringsW();
  for (const wchar_t* entry = block; entry && *entry; entry += wcslen(entry) + 1)
  {
    std::wstring_view view(entry);
    bool skip = false;
    for (const auto name : STEAM_VARIABLES)
    {
      const std::wstring prefix(name.begin(), name.end());
      if (view.size() > prefix.size() && view.compare(0, prefix.size(), prefix) == 0 &&
          view[prefix.size()] == L'=')
        skip = true;
    }
    if (!skip)
    {
      environment.append(view);
      environment.push_back(L'\0');
    }
  }
  if (block)
    FreeEnvironmentStringsW(block);
  environment.push_back(L'\0');

  std::wstring commandLine = L"\"" + vrcmd.wstring() + L"\" --hidedashboard";
  STARTUPINFOW startup{};
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process{};
  if (!CreateProcessW(nullptr, commandLine.data(), nullptr, nullptr, FALSE,
                      CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT, environment.data(), nullptr,
                      &startup, &process))
  {
    CLog::Log(LOGWARNING, "OpenXR: unable to start vrcmd (error {})", GetLastError());
    return false;
  }
  CloseHandle(process.hThread);
  std::thread(
      [handle = process.hProcess]
      {
        DWORD code{0};
        WaitForSingleObject(handle, INFINITE);
        GetExitCodeProcess(handle, &code);
        CloseHandle(handle);
        CLog::Log(LOGINFO, "OpenXR: vrcmd --hidedashboard exited with {}", code);
      })
      .detach();
  return true;
#elif defined(TARGET_ANDROID)
  return false;
#else
  std::vector<std::string> kept;
  for (char** entry = environ; entry && *entry; ++entry)
  {
    if (!IsSteamVariable(*entry) && std::string_view(*entry).rfind("LD_LIBRARY_PATH=", 0) != 0 &&
        std::string_view(*entry).rfind("LD_PRELOAD=", 0) != 0)
      kept.emplace_back(*entry);
  }
  std::vector<char*> envp;
  for (auto& entry : kept)
    envp.push_back(entry.data());
  envp.push_back(nullptr);

  const std::string program = vrcmd.string();
  char* argv[] = {const_cast<char*>(program.c_str()), const_cast<char*>("--hidedashboard"),
                  nullptr};

  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
  posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
  posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);

  pid_t pid{0};
  const int result = posix_spawn(&pid, program.c_str(), &actions, nullptr, argv, envp.data());
  posix_spawn_file_actions_destroy(&actions);
  if (result != 0)
  {
    CLog::Log(LOGWARNING, "OpenXR: unable to start vrcmd (error {})", result);
    return false;
  }
  std::thread(
      [pid]
      {
        int status{0};
        waitpid(pid, &status, 0);
        CLog::Log(LOGINFO, "OpenXR: vrcmd --hidedashboard exited with {}",
                  WIFEXITED(status) ? WEXITSTATUS(status) : -1);
      })
      .detach();
  return true;
#endif
}

} // namespace KODI::WINDOWING::OPENXR::STEAMVR

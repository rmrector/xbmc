/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "Edge264MvcApi.h"

#ifdef TARGET_WINDOWS
#include <windows.h>
#endif

namespace
{
#ifdef TARGET_WINDOWS
constexpr wchar_t DLL_NAME[] = L"edge264mvc.2.dll";

template<typename T>
bool Resolve(HMODULE module, const char* name, T& out)
{
  out = reinterpret_cast<T>(reinterpret_cast<void*>(GetProcAddress(module, name)));
  return out != nullptr;
}

bool Load(Edge264MvcApi& api)
{
  // Next to the executable only, so no other DLL of that name is picked up
  const HMODULE module = LoadLibraryExW(DLL_NAME, nullptr, LOAD_LIBRARY_SEARCH_APPLICATION_DIR);
  if (!module)
    return false;

  const bool ok = Resolve(module, "edge264mvc_default_settings", api.default_settings) &&
                  Resolve(module, "edge264mvc_open", api.open) &&
                  Resolve(module, "edge264mvc_close", api.close) &&
                  Resolve(module, "edge264mvc_send_nal", api.send_nal) &&
                  Resolve(module, "edge264mvc_send_end", api.send_end) &&
                  Resolve(module, "edge264mvc_receive_frame", api.receive_frame) &&
                  Resolve(module, "edge264mvc_release_frame", api.release_frame) &&
                  Resolve(module, "edge264mvc_flush", api.flush) &&
                  Resolve(module, "edge264mvc_version", api.version);
  if (!ok)
    FreeLibrary(module);
  return ok;
}
#else
bool Load(Edge264MvcApi& api)
{
  api = {edge264mvc_default_settings, edge264mvc_open,          edge264mvc_close,
         edge264mvc_send_nal,         edge264mvc_send_end,      edge264mvc_receive_frame,
         edge264mvc_release_frame,    edge264mvc_flush,         edge264mvc_version};
  return true;
}
#endif
} // namespace

const Edge264MvcApi* Edge264MvcApi::Get()
{
  static const Edge264MvcApi* const api = []() -> const Edge264MvcApi*
  {
    static Edge264MvcApi loaded{};
    return Load(loaded) ? &loaded : nullptr;
  }();
  return api;
}

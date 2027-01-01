/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <edge264mvc.h>

//! The edge264-mvc entry points the codec uses.
struct Edge264MvcApi
{
  decltype(&edge264mvc_default_settings) default_settings;
  decltype(&edge264mvc_open) open;
  decltype(&edge264mvc_close) close;
  decltype(&edge264mvc_send_nal) send_nal;
  decltype(&edge264mvc_send_end) send_end;
  decltype(&edge264mvc_receive_frame) receive_frame;
  decltype(&edge264mvc_release_frame) release_frame;
  decltype(&edge264mvc_flush) flush;
  decltype(&edge264mvc_version) version;

  /*!
   * \brief The entry points of the library, which Windows loads at runtime
   * from a DLL next to the executable.
   * \return nullptr when the library is missing or lacks an entry point
   */
  static const Edge264MvcApi* Get();
};

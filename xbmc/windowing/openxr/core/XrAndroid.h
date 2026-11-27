/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

// openxr_platform.h declares the Android structures only if this is set before its first include,
// so every file that includes openxr_platform.h must include this one first. It also uses jobject
// without including its header.
#if defined(TARGET_ANDROID)
#define XR_USE_PLATFORM_ANDROID
#include <jni.h>
#endif

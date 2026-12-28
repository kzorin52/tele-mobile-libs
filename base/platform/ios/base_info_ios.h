// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "base/platform/mobile/base_info_mobile.h"

namespace Platform {

inline constexpr bool IsIOS() { return true; }
inline constexpr bool IsAndroid() { return false; }

} // namespace Platform

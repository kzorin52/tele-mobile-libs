// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "base/platform/base_platform_process.h"

#include <UIKit/UIKit.h>

namespace base::Platform {

void ActivateProcessWindow(int64 pid, WId windowId) {
}

void ActivateThisProcessWindow(WId windowId) {
	[reinterpret_cast<UIView*>(windowId).window makeKeyWindow];
}

} // namespace base::Platform

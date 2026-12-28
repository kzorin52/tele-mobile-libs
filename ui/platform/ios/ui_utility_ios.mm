// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/platform/ui_platform_utility.h"

#include <UIKit/UIKit.h>

namespace Ui::Platform {

bool IsApplicationActive() {
	return [UIApplication sharedApplication].applicationState
		== UIApplicationStateActive;
}

} // namespace Ui::Platform

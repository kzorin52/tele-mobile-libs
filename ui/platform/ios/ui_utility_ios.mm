// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/platform/ios/ui_utility_ios.h"

#include <QtWidgets/QWidget>

#include <UIKit/UIKit.h>

namespace Ui::Platform {

bool IsApplicationActive() {
	return [UIApplication sharedApplication].applicationState
		== UIApplicationStateActive;
}

bool IsMaximizedNatively(not_null<QWidget*> window) {
	return window->isMaximized();
}

} // namespace Ui::Platform

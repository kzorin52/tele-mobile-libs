// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "base/platform/base_platform_haptic.h"

#include <UIKit/UIKit.h>

namespace base::Platform {

void Haptic() {
	static UIImpactFeedbackGenerator *generator
		= [[UIImpactFeedbackGenerator alloc]
			initWithStyle:UIImpactFeedbackStyleLight];
	[generator impactOccurred];
}

bool IsSwipeBackEnabled() {
	return true;
}

} // namespace base::Platform

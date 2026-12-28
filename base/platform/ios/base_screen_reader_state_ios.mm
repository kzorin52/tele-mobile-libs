// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "base/platform/ios/base_screen_reader_state_ios.h"

#include "base/integration.h"

#include <UIKit/UIKit.h>

namespace base::Platform {

IosScreenReaderState::IosScreenReaderState()
: _isActive(UIAccessibilityIsVoiceOverRunning()) {
	_observer = [[[NSNotificationCenter defaultCenter]
		addObserverForName:UIAccessibilityVoiceOverStatusDidChangeNotification
		object:nil
		queue:[NSOperationQueue mainQueue]
		usingBlock:^(NSNotification *) {
			Integration::Instance().enterFromEventLoop([&] {
				_isActive = UIAccessibilityIsVoiceOverRunning();
			});
		}] retain];
}

IosScreenReaderState::~IosScreenReaderState() {
	id observer = static_cast<id>(_observer);
	[[NSNotificationCenter defaultCenter] removeObserver:observer];
	[observer release];
}

bool IosScreenReaderState::active() const {
	return _isActive.current();
}

rpl::producer<bool> IosScreenReaderState::activeValue() const {
	return _isActive.value();
}

} // namespace base::Platform

// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/platform/ui_platform_window_insets.h"

#include "base/integration.h"

#include <QtGui/QWindow>

#include <UIKit/UIKit.h>

namespace Ui::Platform {
namespace {

class KeyboardTracker final {
public:
	KeyboardTracker();

	[[nodiscard]] rpl::producer<int> heightValue() const {
		return _height.value();
	}

private:
	void update(NSNotification *notification);

	rpl::variable<int> _height = 0;

};

KeyboardTracker::KeyboardTracker() {
	[[NSNotificationCenter defaultCenter]
		addObserverForName:UIKeyboardWillChangeFrameNotification
		object:nil
		queue:nil
		usingBlock:^(NSNotification *notification) {
			update(notification);
		}];
}

void KeyboardTracker::update(NSNotification *notification) {
	const auto value = (NSValue*)[notification.userInfo
		objectForKey:UIKeyboardFrameEndUserInfoKey];
	const auto frame = [value CGRectValue];
	const auto screen = [UIScreen mainScreen].bounds;
	const auto bottom = CGRectGetMaxY(screen);
	const auto docked = CGRectIntersectsRect(frame, screen)
		&& (CGRectGetMaxY(frame) >= bottom);
	const auto height = docked
		? int(std::ceil(bottom - CGRectGetMinY(frame)))
		: 0;
	base::Integration::Instance().enterFromEventLoop([&] {
		_height = height;
	});
}

} // namespace

int StatusBarHeight(not_null<QWindow*> window) {
	const auto view = reinterpret_cast<UIView*>(window->winId());
	const auto manager = view.window.windowScene.statusBarManager;
	return (manager && !manager.statusBarHidden)
		? int(std::ceil(CGRectGetHeight(manager.statusBarFrame)))
		: 0;
}

rpl::producer<int> KeyboardHeightValue() {
	static const auto tracker = new KeyboardTracker();
	return tracker->heightValue();
}

} // namespace Ui::Platform

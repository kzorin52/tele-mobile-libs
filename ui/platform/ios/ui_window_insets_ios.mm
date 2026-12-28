// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/platform/ios/ui_window_insets_ios.h"

#include "base/event_filter.h"
#include "base/integration.h"

#include <QtCore/QEvent>
#include <QtGui/QWindow>
#include <QtWidgets/QWidget>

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

rpl::producer<QMargins> SafeAreaInsetsValue(not_null<QWidget*> window) {
	return [=](auto consumer) {
		auto result = rpl::lifetime();

		const auto last = result.make_state<std::optional<QMargins>>();
		const auto push = [=] {
			const auto handle = window->windowHandle();
			const auto now = handle ? handle->safeAreaMargins() : QMargins();
			if (*last != now) {
				*last = now;
				consumer.put_next_copy(now);
			}
		};
		base::install_event_filter(window, [=](not_null<QEvent*> e) {
			switch (e->type()) {
			case QEvent::WinIdChange:
			case QEvent::Show:
			case QEvent::Resize:
			case QEvent::SafeAreaMarginsChange:
				push();
				break;
			default: break;
			}
			return base::EventFilterResult::Continue;
		}, result);
		push();

		return result;
	};
}

rpl::producer<int> KeyboardHeightValue() {
	static const auto tracker = new KeyboardTracker();
	return tracker->heightValue();
}

} // namespace Ui::Platform

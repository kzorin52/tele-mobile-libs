// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/platform/ui_platform_window_insets.h"

#include "base/event_filter.h"
#include "base/weak_ptr.h"

#include <crl/crl_on_main.h>

#include <QtCore/QEvent>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <QtGui/QWindow>
#include <QtWidgets/QWidget>

namespace Ui::Platform {

rpl::producer<QMargins> SafeAreaInsetsValue(not_null<QWidget*> window) {
	return [=](auto consumer) {
		auto result = rpl::lifetime();

		const auto alive = result.make_state<base::has_weak_ptr>();
		const auto last = result.make_state<std::optional<QMargins>>();
		const auto push = [=] {
			const auto handle = window->windowHandle();
			auto now = handle ? handle->safeAreaMargins() : QMargins();
#ifdef Q_OS_IOS
			if (handle && !now.left() && !now.right() && !now.bottom()) {
				now.setTop(StatusBarHeight(handle));
			}
#endif // Q_OS_IOS
			if (*last != now) {
				*last = now;
				consumer.put_next_copy(now);
			}
		};
		const auto tracked = result.make_state<QPointer<QWindow>>();
		const auto tracking = result.make_state<rpl::lifetime>();
		const auto track = [=] {
			const auto handle = window->windowHandle();
			if (*tracked == handle) {
				return;
			}
			*tracked = handle;
			tracking->destroy();
			if (handle) {
				base::install_event_filter(handle, [=](not_null<QEvent*> e) {
					if (e->type() == QEvent::SafeAreaMarginsChange) {
						push();
					}
					return base::EventFilterResult::Continue;
				}, *tracking);
			}
		};
		base::install_event_filter(window, [=](not_null<QEvent*> e) {
			switch (e->type()) {
			case QEvent::WinIdChange:
			case QEvent::Show:
			case QEvent::Resize:
				track();
				push();
				for (const auto delay : { 0, 100, 500 }) {
					QTimer::singleShot(delay, window, crl::guard(alive, push));
				}
				break;
			default: break;
			}
			return base::EventFilterResult::Continue;
		}, result);
		track();
		push();

		return result;
	};
}

} // namespace Ui::Platform

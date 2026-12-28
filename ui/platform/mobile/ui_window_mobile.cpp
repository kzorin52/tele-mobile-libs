// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/platform/mobile/ui_window_mobile.h"

#include "ui/qt_object_factory.h"
#include "ui/rp_widget.h"
#include "base/invoke_queued.h"

#include <QtGui/QScreen>

namespace Ui::Platform {

WindowHelper::WindowHelper(not_null<RpWidget*> window)
: BasicWindowHelper(window)
, _body(Ui::CreateChild<RpWidget>(window.get())) {
	window->setWindowFlag(Qt::ExpandedClientAreaHint);
	window->setWindowState(Qt::WindowMaximized);
	fillScreen();

	window->sizeValue(
	) | rpl::on_next([=](QSize size) {
		_body->setGeometry(QRect(QPoint(), size));
	}, _body->lifetime());

	window->events(
	) | rpl::on_next([=](not_null<QEvent*> e) {
		if (e->type() == QEvent::WindowStateChange) {
			InvokeQueued(window, [=] { enforceFilledState(); });
		}
	}, window->lifetime());
}

not_null<RpWidget*> WindowHelper::body() {
	return _body;
}

QMargins WindowHelper::frameMargins() {
	return QMargins();
}

void WindowHelper::setMinimumSize(QSize size) {
}

void WindowHelper::setFixedSize(QSize size) {
}

void WindowHelper::setStaysOnTop(bool enabled) {
}

void WindowHelper::setGeometry(QRect rect) {
	if (window()->isHidden()) {
		fillScreen();
	}
}

void WindowHelper::showNormal() {
	window()->showMaximized();
}

void WindowHelper::setupBodyTitleAreaEvents() {
}

void WindowHelper::fillScreen() {
	if (const auto screen = window()->screen()) {
		window()->setGeometry(screen->geometry());
	}
}

void WindowHelper::enforceFilledState() {
	const auto state = window()->windowState();
	const auto filled = Qt::WindowMaximized | Qt::WindowFullScreen;
	if (!(state & Qt::WindowMinimized) && (state & filled)) {
		return;
	}
	const auto restored = state & ~Qt::WindowMinimized;
	window()->setWindowState((restored & filled)
		? restored
		: (restored | Qt::WindowMaximized));
}

std::unique_ptr<BasicWindowHelper> CreateSpecialWindowHelper(
		not_null<RpWidget*> window) {
	return std::make_unique<WindowHelper>(window);
}

bool NativeWindowFrameSupported() {
	return false;
}

rpl::producer<FullScreenEvent> FullScreenEvents(
		not_null<RpWidget*> window) {
	return rpl::never<FullScreenEvent>();
}

} // namespace Ui::Platform

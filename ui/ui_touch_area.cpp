// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/ui_touch_area.h"

#include "base/qt/qt_common_adapters.h"
#include "ui/ui_touch_input.h"
#include "ui/ui_utility.h"

#include <QtGui/QtEvents>
#include <QtWidgets/QApplication>

namespace Ui {

TouchArea::TouchArea(
	not_null<QWidget*> widget,
	TouchScrollerHost &&host,
	Fn<void(bool)> maybePressing)
: _widget(widget)
, _maybePressing(std::move(maybePressing))
, _scroller(std::move(host))
, _holdTimer([=] { hold(); }) {
}

void TouchArea::handle(not_null<QTouchEvent*> e) {
	switch (e->type()) {
	case QEvent::TouchBegin: return begin(e);
	case QEvent::TouchUpdate: return update(e);
	case QEvent::TouchEnd: return end(e);
	case QEvent::TouchCancel: return cancel();
	default: return;
	}
}

void TouchArea::begin(not_null<QTouchEvent*> e) {
	if (_pressed || e->touchPoints().isEmpty()) {
		return;
	}
	const auto weak = base::make_weak(this);
	_pressed = true;
	_start = e->touchPoints().front().screenPos().toPoint();
	_scrolling = _scroller.press(e);
	if (!weak) {
		return;
	} else if (!_scrolling) {
		_holdTimer.callOnce(QApplication::startDragTime());
	}
	_maybePressing(!_scrolling);
}

void TouchArea::update(not_null<QTouchEvent*> e) {
	if (!_pressed || e->touchPoints().isEmpty()) {
		return;
	}
	const auto weak = base::make_weak(this);
	_scroller.track(e);
	if (!weak || _scrolling) {
		return;
	}
	if ((_scroller.point().toPoint() - _start).manhattanLength()
		>= QApplication::startDragDistance()) {
		_holdTimer.cancel();
		_scrolling = true;
		_maybePressing(false);
		if (weak) {
			_scroller.drag();
		}
	}
}

void TouchArea::end(not_null<QTouchEvent*> e) {
	if (!_pressed) {
		return;
	}
	const auto weak = base::make_weak(this);
	_pressed = false;
	_holdTimer.cancel();
	if (_scrolling) {
		_scroller.release(e);
	} else {
		tap();
	}
	if (weak) {
		_maybePressing(false);
	}
}

void TouchArea::cancel() {
	const auto weak = base::make_weak(this);
	_pressed = _scrolling = false;
	_holdTimer.cancel();
	_scroller.cancel();
	if (weak) {
		_maybePressing(false);
	}
}

void TouchArea::hold() {
	const auto weak = base::make_weak(this);
	if (SendTouchHold(_widget, _start) && weak) {
		_pressed = false;
	}
}

void TouchArea::tap() {
	if (!_widget->window()) {
		return;
	}
	const auto weak = base::make_weak(this);
	const auto start = _start;
	const auto widget = _widget;
	const auto send = [&](QEvent::Type type, Qt::MouseButton button) {
		if (weak) {
			SendSynteticMouseEvent(widget, type, button, start);
		}
	};
	send(QEvent::MouseMove, Qt::NoButton);
	send(QEvent::MouseButtonPress, Qt::LeftButton);
	send(QEvent::MouseButtonRelease, Qt::LeftButton);
}

} // namespace Ui

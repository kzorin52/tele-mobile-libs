// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "base/timer.h"
#include "ui/ui_touch_scroller.h"

namespace Ui {

class TouchArea final : public base::has_weak_ptr {
public:
	TouchArea(
		not_null<QWidget*> widget,
		TouchScrollerHost &&host,
		Fn<void(bool)> maybePressing);

	void handle(not_null<QTouchEvent*> e);

private:
	void begin(not_null<QTouchEvent*> e);
	void update(not_null<QTouchEvent*> e);
	void end(not_null<QTouchEvent*> e);
	void cancel();
	void hold();
	void tap();

	const not_null<QWidget*> _widget;
	const Fn<void(bool)> _maybePressing;
	TouchScroller _scroller;
	base::Timer _holdTimer;
	QPoint _start;
	bool _pressed = false;
	bool _scrolling = false;

};

} // namespace Ui

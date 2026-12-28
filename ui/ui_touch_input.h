// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "base/basic_types.h"
#include "base/timer.h"

#include <crl/crl_time.h>

#include <QtCore/QPoint>

class QWidget;

namespace Ui {

class RpWidget;

[[nodiscard]] int TouchFlickLimit();
[[nodiscard]] int TouchOverscrollMultiplier(bool pullSide);
[[nodiscard]] crl::time TouchCatchDelay();

[[nodiscard]] QPoint TouchDecelerated(QPoint speed, int elapsed);
[[nodiscard]] QPoint TouchReleaseSpeed(QPoint speed, crl::time measuredAt);
[[nodiscard]] bool TouchFlingStep(QPoint speed, int *elapsed, QPoint *delta);

// Asks for one display refresh, answered by crl::on_main_update_requests().
void RequestDisplayFrame();

class TouchFlingTimer final {
public:
	explicit TouchFlingTimer(Fn<void()> callback = nullptr);

	void setCallback(Fn<void()> callback);
	void start();
	void cancel();

private:
	void frame();

	Fn<void()> _callback;
	base::Timer _timer;
	crl::time _lastFrame = 0;
	rpl::lifetime _frames;

};

void SendTouchLeave(not_null<QWidget*> widget);
[[nodiscard]] bool SendTouchHold(
	not_null<QWidget*> widget,
	QPoint globalPosition);

void CloseByOutsideTap(not_null<RpWidget*> widget, Fn<bool()> close);
void HandleTouchAsMouse(not_null<RpWidget*> widget);
void HandleSliderTouch(
	not_null<RpWidget*> widget,
	Fn<bool()> horizontal);

} // namespace Ui

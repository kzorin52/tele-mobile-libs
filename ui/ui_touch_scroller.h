// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "base/timer.h"
#include "base/weak_ptr.h"
#include "ui/ui_touch_kinetics.h"

#include <rpl/lifetime.h>

class QTouchEvent;

namespace Ui {

struct TouchScrollerHost {
	Fn<TouchRange(Qt::Orientation)> range;
	Fn<int(Qt::Orientation)> position;
	Fn<bool(Qt::Orientation, int)> scroll;
	Fn<void(Qt::Orientation, TouchMotion)> motion;
	Fn<float64(Qt::Orientation)> remainder;
	Fn<void(Qt::Orientation, float64)> showRemainder;
};

class TouchScroller final : public base::has_weak_ptr {
public:
	explicit TouchScroller(TouchScrollerHost &&host);
	~TouchScroller();

	[[nodiscard]] bool press(not_null<QTouchEvent*> e);
	void track(not_null<QTouchEvent*> e);
	void drag();
	bool release(not_null<QTouchEvent*> e);
	void cancel();
	void stop();

	[[nodiscard]] QPointF point() const {
		return _point;
	}

private:
	[[nodiscard]] QPointF locate(not_null<QTouchEvent*> e);
	void startFrames();
	void stopFrames();
	void runClock(bool running);
	void frame();
	void finish();
	void sync();
	void apply();
	[[nodiscard]] bool applyPosition(int position);
	void applyRemainder(float64 remainder);
	void report(TouchMotion motion);
	[[nodiscard]] std::optional<Qt::Orientation> chooseAxis() const;
	[[nodiscard]] TouchRange range() const;

	const TouchScrollerHost _host;
	TouchKinetics _kinetics;
	base::Timer _timer;
	rpl::lifetime _frames;
	Qt::Orientation _axis = Qt::Vertical;
	QPointF _pressed;
	QPointF _point;
	QPointF _fingerShift;
	int _finger = 0;
	TouchRange _limits;
	int _applied = 0;
	float64 _lastFrame = 0.;
	TouchMotion _reported = TouchMotion::None;
	Qt::Orientation _reportedAxis = Qt::Vertical;
	bool _allowed = false;
	bool _caught = false;
	bool _clockRunning = false;

};

} // namespace Ui

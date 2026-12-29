// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/ui_touch_scroller.h"

#include "base/qt/qt_common_adapters.h"
#include "ui/platform/ui_platform_touch_clock.h"
#include "ui/ui_touch_input.h"

#include <crl/crl_on_main.h>
#include <crl/crl_time.h>

#include <QtGui/QtEvents>
#include <QtWidgets/QApplication>

namespace Ui {
namespace {

#ifdef Q_OS_IOS
constexpr auto kFrameFallback = crl::time(100);
#else // Q_OS_IOS
constexpr auto kFrameInterval = crl::time(8);
#endif // Q_OS_IOS

[[nodiscard]] float64 TouchTime(not_null<QTouchEvent*> e) {
#ifdef Q_OS_IOS
	return Platform::ExactTouchTime(e->timestamp());
#else // Q_OS_IOS
	return float64(e->timestamp());
#endif // Q_OS_IOS
}

[[nodiscard]] Platform::FrameTime FrameNow() {
#ifdef Q_OS_IOS
	return Platform::FrameClock();
#else // Q_OS_IOS
	return {
		.now = crl::profile() / 1000.,
		.interval = float64(kFrameInterval),
	};
#endif // Q_OS_IOS
}

[[nodiscard]] bool Scrollable(const TouchRange &range) {
	return (range.restTill > range.restFrom)
		|| range.bandFrom
		|| range.bandTill;
}

[[nodiscard]] bool Resized(const TouchRange &was, const TouchRange &now) {
	return (was.restFrom != now.restFrom)
		|| (was.freeFrom != now.freeFrom)
		|| (was.freeTill != now.freeTill)
		|| (was.restTill != now.restTill)
		|| (was.viewport != now.viewport);
}

} // namespace

TouchScroller::TouchScroller(TouchScrollerHost &&host)
: _host(std::move(host))
, _timer([=] { frame(); }) {
}

TouchScroller::~TouchScroller() {
	stopFrames();
}

bool TouchScroller::press(not_null<QTouchEvent*> e) {
#ifdef Q_OS_IOS
	Platform::TrackTouchTimes();
#endif // Q_OS_IOS
	_timer.cancel();
	_frames.destroy();
	_caught = _allowed = _kinetics.moving();
	const auto &point = e->touchPoints().front();
	_finger = point.id();
	_fingerShift = QPointF();
	_pressed = _point = point.screenPos();
	_kinetics.press(_point, TouchTime(e));
	const auto caught = _caught;
	report(caught ? TouchMotion::Drag : TouchMotion::None);
	return caught;
}

QPointF TouchScroller::locate(not_null<QTouchEvent*> e) {
	const auto &points = e->touchPoints();
	for (const auto &point : points) {
		if (point.id() == _finger) {
			return point.screenPos() + _fingerShift;
		}
	}
	for (const auto &point : points) {
		if (point.state() != Qt::TouchPointReleased) {
			_finger = point.id();
			_fingerShift = _point - point.screenPos();
			break;
		}
	}
	return _point;
}

void TouchScroller::track(not_null<QTouchEvent*> e) {
	if (e->touchPoints().isEmpty()) {
		return;
	}
	_point = locate(e);
	_kinetics.track(_point, TouchTime(e));
	if (_kinetics.motion() == TouchMotion::Drag) {
		sync();
		_kinetics.follow(range());
		_lastFrame = FrameNow().now;
		apply();
	} else if (_allowed) {
		drag();
	}
}

void TouchScroller::drag() {
	_allowed = true;
	const auto axis = chooseAxis();
	if (!axis || _kinetics.motion() == TouchMotion::Drag) {
		return;
	}
	_axis = *axis;
	_applied = _host.position(_axis);
	_limits = range();
	_lastFrame = 0.;
	runClock(true);
	const auto remainder = _host.remainder ? _host.remainder(_axis) : 0.;
	_kinetics.drag(_axis, _applied + remainder, _limits);
	report(TouchMotion::Drag);
}

std::optional<Qt::Orientation> TouchScroller::chooseAxis() const {
	const auto travel = _point - _pressed;
	const auto x = std::abs(travel.x());
	const auto y = std::abs(travel.y());
	const auto suits = [&](Qt::Orientation axis) {
		const auto own = (axis == Qt::Vertical) ? y : x;
		const auto cross = (axis == Qt::Vertical) ? x : y;
		return (own >= QApplication::startDragDistance())
			&& (2 * own >= cross)
			&& Scrollable(_host.range(axis));
	};
	const auto main = (x > y) ? Qt::Horizontal : Qt::Vertical;
	const auto other = (x > y) ? Qt::Vertical : Qt::Horizontal;
	return suits(main)
		? std::make_optional(main)
		: suits(other)
		? std::make_optional(other)
		: std::nullopt;
}

bool TouchScroller::release(not_null<QTouchEvent*> e) {
	_allowed = false;
	if (!base::take(_caught) && _kinetics.motion() != TouchMotion::Drag) {
		return false;
	}
	sync();
	_kinetics.release(TouchTime(e), range());
	if (!_kinetics.moving()) {
		finish();
		return false;
	}
	const auto weak = base::make_weak(this);
	report(_kinetics.motion());
	if (!weak || !_kinetics.moving()) {
		return false;
	}
	startFrames();
	frame();
	return weak && _kinetics.moving();
}

void TouchScroller::cancel() {
	_allowed = false;
	if (!base::take(_caught) && _kinetics.motion() != TouchMotion::Drag) {
		return;
	}
	sync();
	const auto limits = range();
	const auto position = std::clamp(
		_applied,
		int(base::SafeRound(limits.restFrom)),
		int(base::SafeRound(limits.restTill)));
	const auto weak = base::make_weak(this);
	if (position != _applied) {
		_host.scroll(_axis, position);
	}
	if (weak) {
		_kinetics.stop();
		finish();
	}
}

void TouchScroller::stop() {
	if (_kinetics.moving()) {
		sync();
		if (_kinetics.moving()) {
			_kinetics.settle(_kinetics.position(), range());
		}
		if (!_kinetics.moving()) {
			finish();
		}
	}
}

void TouchScroller::finish() {
	stopFrames();
	const auto limits = range();
	if (_host.remainder
		&& _applied == _host.position(_axis)
		&& _applied >= limits.restFrom
		&& _applied <= limits.restTill) {
		const auto shown = _applied + _host.remainder(_axis);
		applyRemainder(std::clamp(
			shown,
			limits.restFrom,
			limits.restTill) - _applied);
	}
	report(TouchMotion::None);
}

void TouchScroller::sync() {
	const auto now = _host.position(_axis);
	const auto limits = range();
	const auto resized = Resized(std::exchange(_limits, limits), limits);
	if (_applied == now) {
		return;
	}
	_kinetics.shift(now - _applied);
	_applied = now;
	if (!resized && _kinetics.moving()) {
		_kinetics.settle(_kinetics.position(), limits);
	}
}

void TouchScroller::apply() {
	if (applyPosition(int(base::SafeRound(_kinetics.position())))) {
		applyRemainder(_kinetics.position() - _applied);
	}
}

void TouchScroller::applyRemainder(float64 remainder) {
	if (_host.showRemainder) {
		_host.showRemainder(_axis, remainder);
	}
}

bool TouchScroller::applyPosition(int position) {
	if (_applied == position) {
		return true;
	}
	const auto weak = base::make_weak(this);
	const auto scrolled = _host.scroll(_axis, position);
	if (!weak) {
		return false;
	}
	_applied = _host.position(_axis);
	_limits = range();
	if (_applied != position) {
		_kinetics.shift(_applied - position);
	}
	if (!scrolled && _kinetics.moving()) {
		_kinetics.stop();
	}
	return true;
}

void TouchScroller::report(TouchMotion motion) {
	if (_reported != motion || _reportedAxis != _axis) {
		_reported = motion;
		_reportedAxis = _axis;
		_host.motion(_axis, motion);
	}
}

TouchRange TouchScroller::range() const {
	return _host.range(_axis);
}

void TouchScroller::startFrames() {
#ifdef Q_OS_IOS
	_timer.callEach(kFrameFallback);
	crl::on_main_update_requests(
	) | rpl::on_next([=] {
		frame();
	}, _frames);
	RequestDisplayFrame();
#else // Q_OS_IOS
	_timer.callEach(kFrameInterval);
#endif // Q_OS_IOS
}

void TouchScroller::stopFrames() {
	_timer.cancel();
	_frames.destroy();
	runClock(false);
}

void TouchScroller::runClock(bool running) {
	if (_clockRunning == running) {
		return;
	}
	_clockRunning = running;
#ifdef Q_OS_IOS
	if (running) {
		Platform::StartFrameClock();
	} else {
		Platform::StopFrameClock();
	}
#endif // Q_OS_IOS
}

void TouchScroller::frame() {
#ifdef Q_OS_IOS
	RequestDisplayFrame();
	if (Platform::TouchLanding()) {
		return;
	}
#endif // Q_OS_IOS
	const auto time = FrameNow();
	if (time.now <= _lastFrame) {
		return;
	}
	_lastFrame = time.now;
	const auto weak = base::make_weak(this);
	sync();
	if (!_kinetics.moving()) {
		finish();
		return;
	}
	_kinetics.advance(time.now, time.interval, range());
	if (_kinetics.moving()) {
		report(_kinetics.motion());
	}
	if (weak) {
		apply();
	}
	if (weak && !_kinetics.moving()) {
		finish();
	}
}

} // namespace Ui

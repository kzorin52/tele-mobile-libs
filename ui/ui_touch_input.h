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
[[nodiscard]] int TouchOverscrollMultiplier();
[[nodiscard]] float64 TouchBand(float64 distance, float64 size);
[[nodiscard]] float64 TouchBand(
	float64 distance,
	float64 size,
	float64 coefficient);
[[nodiscard]] float64 TouchBandInverse(float64 shift, int size);
[[nodiscard]] crl::time TouchCatchDelay();

[[nodiscard]] QPoint TouchDecelerated(QPoint speed, int elapsed);
[[nodiscard]] QPoint TouchReleaseSpeed(QPoint speed, crl::time measuredAt);
[[nodiscard]] bool TouchFlingStep(QPoint speed, int *elapsed, QPoint *delta);

[[nodiscard]] std::optional<Qt::Orientation> TouchDirection(QPointF delta);

class TouchVelocity final {
public:
	void reset();
	void add(QPointF position, ulong time);
	[[nodiscard]] QPointF value(ulong now) const;

private:
	struct Sample {
		QPointF position;
		ulong time = 0;
	};
	std::vector<Sample> _samples;

};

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

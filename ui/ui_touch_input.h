// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "base/basic_types.h"

#include <QtCore/QPoint>

class QWidget;

namespace Ui {

class RpWidget;

[[nodiscard]] float64 TouchBand(float64 distance, float64 size);
[[nodiscard]] float64 TouchBand(
	float64 distance,
	float64 size,
	float64 coefficient);
[[nodiscard]] float64 TouchBandInverse(float64 shift, float64 size);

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

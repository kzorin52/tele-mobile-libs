// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "base/basic_types.h"

#include <QtCore/QPointF>

namespace Ui {

struct TouchRange {
	float64 restFrom = 0.;
	float64 freeFrom = 0.;
	float64 freeTill = 0.;
	float64 restTill = 0.;
	float64 viewport = 0.;
	bool bandFrom = false;
	bool bandTill = false;
};

enum class TouchMotion : uchar {
	None,
	Drag,
	Glide,
	Return,
};

class TouchKinetics final {
public:
	void press(QPointF point, float64 time);
	void track(QPointF point, float64 time);
	void drag(
		Qt::Orientation axis,
		float64 position,
		const TouchRange &range);
	void follow(const TouchRange &range);
	void release(float64 time, const TouchRange &range);
	void settle(float64 position, const TouchRange &range);
	void advance(float64 time, float64 interval, const TouchRange &range);
	void shift(float64 delta);
	void stop();

	[[nodiscard]] TouchMotion motion() const {
		return _motion;
	}
	[[nodiscard]] bool moving() const {
		return (_motion == TouchMotion::Glide)
			|| (_motion == TouchMotion::Return);
	}
	[[nodiscard]] float64 position() const {
		return _position;
	}

private:
	[[nodiscard]] float64 coordinate() const;
	[[nodiscard]] float64 trackedSpeed() const;
	void takeSpeed();
	void buildUp(bool inside);
	void resetBuildUp();
	void launch(float64 speed, const TouchRange &range);
	void glide(float64 elapsed, const TouchRange &range);
	void giveBack(float64 elapsed, const TouchRange &range);

	QPointF _point;
	QPointF _sampled;
	QPointF _sample;
	QPointF _sampleBefore;
	float64 _sampleTime = 0.;
	int _samples = 0;

	Qt::Orientation _axis = Qt::Vertical;
	TouchMotion _motion = TouchMotion::None;
	float64 _position = 0.;
	float64 _grabbed = 0.;
	float64 _grabbedAt = 0.;
	float64 _followedAt = 0.;
	float64 _restFrom = 0.;
	float64 _restTill = 0.;
	float64 _dragged = 0.;
	float64 _speed = 0.;
	float64 _speedBefore = 0.;

	float64 _startTime = 0.;
	float64 _startPosition = 0.;
	float64 _startSpeed = 0.;
	float64 _edge = 0.;
	int _side = 0;
	bool _started = false;

	int _flicks = 0;
	float64 _flickTime = 0.;
	float64 _multiplier = 1.;
	float64 _multiplierBefore = 1.;
	bool _forward = false;

};

} // namespace Ui

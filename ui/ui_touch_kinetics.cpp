// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/ui_touch_kinetics.h"

#include "ui/ui_touch_input.h"

#include <algorithm>
#include <cmath>

namespace Ui {
namespace {

constexpr auto kGlideLeft = 0.998;
constexpr auto kGlideReach = kGlideLeft / (1. - kGlideLeft);
constexpr auto kReturnDecay = 0.01005;
constexpr auto kSampleMinimum = 1.;
constexpr auto kSampleShare = 0.2;
constexpr auto kReleaseShare = 0.25;
constexpr auto kRestTime = 100.;
constexpr auto kGlideMinimum = 0.25;
constexpr auto kStopSpeed = 0.01;
constexpr auto kStopDistance = 0.5;
constexpr auto kFlickMinimum = 0.6;
constexpr auto kFlickHold = 0.13;
constexpr auto kFlickTimeout = 1000.;
constexpr auto kFlicksForBuildUp = 3;
constexpr auto kFlickDistance = 240.;
constexpr auto kFlickDistanceShare = 0.9;
constexpr auto kMultiplierLimit = 16.;

[[nodiscard]] float64 GlideDecay() {
	static const auto result = -std::log(kGlideLeft);
	return result;
}

[[nodiscard]] float64 Stretch(float64 raw, const TouchRange &range) {
	return (raw < range.restFrom)
		? (range.restFrom - (range.bandFrom
			? TouchBand(range.restFrom - raw, range.viewport)
			: 0.))
		: (raw > range.restTill)
		? (range.restTill + (range.bandTill
			? TouchBand(raw - range.restTill, range.viewport)
			: 0.))
		: raw;
}

[[nodiscard]] float64 Unstretch(float64 position, const TouchRange &range) {
	return (position < range.restFrom)
		? (range.restFrom
			- TouchBandInverse(range.restFrom - position, range.viewport))
		: (position > range.restTill)
		? (range.restTill
			+ TouchBandInverse(position - range.restTill, range.viewport))
		: position;
}

[[nodiscard]] int Outside(float64 position, const TouchRange &range) {
	return (position < range.restFrom)
		? -1
		: (position > range.restTill)
		? 1
		: 0;
}

[[nodiscard]] int Sticky(float64 position, const TouchRange &range) {
	return (position < range.freeFrom)
		? -1
		: (position > range.freeTill)
		? 1
		: 0;
}

} // namespace

void TouchKinetics::press(QPointF point, float64 time) {
	if (_motion != TouchMotion::Glide || time - _flickTime > kFlickTimeout) {
		resetBuildUp();
	}
	_multiplierBefore = _multiplier;
	_motion = TouchMotion::None;
	_point = _sampled = point;
	_sampleTime = time;
	_samples = 0;
	_speed = _speedBefore = 0.;
}

void TouchKinetics::track(QPointF point, float64 time) {
	_point = point;
	const auto elapsed = time - _sampleTime;
	if (elapsed < kSampleMinimum) {
		return;
	}
	_sampleBefore = _sample;
	_sample = (point - _sampled) / elapsed;
	_sampled = point;
	_sampleTime = time;
	++_samples;
}

float64 TouchKinetics::coordinate() const {
	return (_axis == Qt::Vertical) ? _point.y() : _point.x();
}

float64 TouchKinetics::trackedSpeed() const {
	const auto value = !_samples
		? QPointF()
		: (_samples == 1)
		? _sample
		: (_sample * kSampleShare + _sampleBefore * (1. - kSampleShare));
	return -((_axis == Qt::Vertical) ? value.y() : value.x());
}

void TouchKinetics::takeSpeed() {
	_speedBefore = _speed;
	_speed = trackedSpeed();
}

void TouchKinetics::drag(
		Qt::Orientation axis,
		float64 position,
		const TouchRange &range) {
	_axis = axis;
	_motion = TouchMotion::Drag;
	_position = position;
	_grabbed = Unstretch(position, range);
	_grabbedAt = _followedAt = coordinate();
	_restFrom = range.restFrom;
	_restTill = range.restTill;
	_dragged = 0.;
	_speed = 0.;
	takeSpeed();
	buildUp(!Outside(position, range));
}

void TouchKinetics::follow(const TouchRange &range) {
	const auto now = coordinate();
	if (_restFrom != range.restFrom || _restTill != range.restTill) {
		_restFrom = range.restFrom;
		_restTill = range.restTill;
		_grabbed = Unstretch(_position, range);
		_grabbedAt = _followedAt;
	}
	_followedAt = now;
	const auto raw = _grabbed - (now - _grabbedAt);
	const auto was = _position;
	const auto side = Outside(raw, range);
	_position = Stretch(raw, range);
	_dragged += _position - was;
	if ((side < 0 && !range.bandFrom) || (side > 0 && !range.bandTill)) {
		_grabbed = _position;
		_grabbedAt = now;
	}
	takeSpeed();
	buildUp(!side);
}

void TouchKinetics::buildUp(bool inside) {
	const auto forward = (_speed > 0.);
	if (!inside
		|| (_speed != 0. && forward != _forward)
		|| std::abs(_speed) < kFlickHold) {
		resetBuildUp();
	}
	if (_speed != 0.) {
		_forward = forward;
	}
	if (_flicks >= kFlicksForBuildUp) {
		const auto step = 1. + (_flicks - kFlicksForBuildUp) / 2.;
		const auto share = std::min(
			std::abs(_dragged) / kFlickDistance,
			kFlickDistanceShare);
		_multiplier = std::min(
			_multiplierBefore + step * share,
			kMultiplierLimit);
	}
}

void TouchKinetics::resetBuildUp() {
	_flicks = 0;
	_multiplier = _multiplierBefore = 1.;
}

void TouchKinetics::release(float64 time, const TouchRange &range) {
	const auto rested = (time - _sampleTime > kRestTime);
	const auto speed = (_motion != TouchMotion::Drag || rested)
		? 0.
		: (_speedBefore != 0.)
		? (_speed * kReleaseShare + _speedBefore * (1. - kReleaseShare))
		: _speed;
	if (std::abs(speed) < kFlickMinimum || Outside(_position, range)) {
		resetBuildUp();
	} else {
		++_flicks;
		_flickTime = time;
	}
	launch(speed, range);
}

void TouchKinetics::settle(float64 position, const TouchRange &range) {
	_position = position;
	resetBuildUp();
	launch(0., range);
}

void TouchKinetics::launch(float64 speed, const TouchRange &range) {
	_started = false;
	_startPosition = _position;
	_startSpeed = speed;
	_side = Outside(_position, range);
	if (!_side) {
		const auto sticky = Sticky(_position, range);
		const auto reach = _position + kGlideReach * speed;
		const auto slow = (std::abs(speed) < kGlideMinimum);
		if (sticky && (slow || Sticky(reach, range))) {
			_side = sticky;
		} else if (slow) {
			_motion = TouchMotion::None;
			return;
		}
	}
	if (_side) {
		_edge = (_side < 0) ? range.restFrom : range.restTill;
		_startPosition -= _edge;
		_multiplier = 1.;
	}
	_motion = _side ? TouchMotion::Return : TouchMotion::Glide;
}

void TouchKinetics::advance(
		float64 time,
		float64 interval,
		const TouchRange &range) {
	if (!moving()) {
		return;
	} else if (!_started) {
		_started = true;
		_startTime = time - interval;
	}
	const auto elapsed = std::max(time - _startTime, 0.);
	if (_motion == TouchMotion::Glide) {
		glide(elapsed, range);
	} else {
		giveBack(elapsed, range);
	}
}

void TouchKinetics::glide(float64 elapsed, const TouchRange &range) {
	const auto decay = GlideDecay();
	const auto reach = kGlideReach * _startSpeed * _multiplier;
	const auto whole = std::log(std::abs(_startSpeed) / kStopSpeed) / decay;
	const auto finished = (elapsed >= whole);
	const auto left = std::exp(-decay * std::min(elapsed, whole));
	const auto position = _startPosition + reach * (1. - left);
	const auto side = Outside(position, range);
	if (!side) {
		_position = position;
		if (finished) {
			launch(0., range);
		}
		return;
	}
	const auto edge = (side < 0) ? range.restFrom : range.restTill;
	const auto crossed = 1. - (edge - _startPosition) / reach;
	const auto sudden = (crossed > 1.) || (side > 0) != (_startSpeed > 0.);
	if ((side < 0) ? !range.bandFrom : !range.bandTill) {
		_position = edge;
		stop();
		return;
	}
	const auto spent = sudden ? elapsed : (-std::log(crossed) / decay);
	_startTime += spent;
	_startSpeed *= sudden ? left : crossed;
	_startPosition = sudden ? (_position - edge) : 0.;
	_edge = edge;
	_side = side;
	_motion = TouchMotion::Return;
	resetBuildUp();
	giveBack(elapsed - spent, range);
}

void TouchKinetics::giveBack(float64 elapsed, const TouchRange &range) {
	const auto edge = (_side < 0) ? range.restFrom : range.restTill;
	const auto left = std::exp(-GlideDecay() * elapsed);
	const auto kept = std::exp(-kReturnDecay * elapsed);
	const auto stretch = kept
		* (_startPosition + kGlideReach * _startSpeed * (1. - left));
	const auto speed = kept * left * _startSpeed;
	if (std::abs(edge - _edge) > kStopDistance) {
		const auto pulled = Outside(_position, range)
			|| Sticky(_position, range);
		_startTime += elapsed;
		launch(pulled ? (speed - kReturnDecay * stretch) : 0., range);
		_started = true;
	} else if (std::abs(stretch) <= kStopDistance
		&& std::abs(speed) < kStopSpeed) {
		_position = edge;
		stop();
	} else {
		_position = edge + stretch;
	}
}

void TouchKinetics::shift(float64 delta) {
	_position += delta;
	_grabbed += delta;
	if (_motion == TouchMotion::Glide) {
		_startPosition += delta;
	} else if (_motion == TouchMotion::Return) {
		_edge += delta;
	}
}

void TouchKinetics::stop() {
	_motion = TouchMotion::None;
	resetBuildUp();
}

} // namespace Ui

// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/widgets/smooth_wheel.h"

#include "ui/effects/animation_value.h"

#include <QtGui/QGuiApplication>
#include <QtGui/QScreen>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QWidget>

namespace Ui {
namespace {

constexpr auto kStepTime = std::chrono::milliseconds(260);
constexpr auto kNotch = 120;

bool Enabled = false;
SmoothWheelHooks Hooks;

} // namespace

void SetSmoothWheelScroll(bool enabled) {
	Enabled = enabled;
}

bool SmoothWheelScroll() {
	return Enabled;
}

void SetSmoothWheelHooks(SmoothWheelHooks hooks) {
	Hooks = std::move(hooks);
}

SmoothWheel::SmoothWheel() {
	_animation.init([=] {
		step();
	});
}

SmoothWheel::~SmoothWheel() {
	// The owner is being destroyed, so no hook is called with it.
	if (base::take(_gliding)) {
		Animations::Manager::ClearHighRate(&_animation);
	}
}

void SmoothWheel::setWidget(not_null<QWidget*> widget) {
	_widget = widget;
}

void SmoothWheel::setGliding(bool gliding) {
	if (_gliding == gliding) {
		return;
	}
	_gliding = gliding;
	if (gliding) {
		const auto screen = _widget
			? _widget->screen()
			: QGuiApplication::primaryScreen();
		Animations::Manager::SetHighRate(
			&_animation,
			screen ? screen->refreshRate() : 0.);
		if (_widget && Hooks.started) {
			Hooks.started(_widget);
		}
	} else {
		Animations::Manager::ClearHighRate(&_animation);
		if (_widget && Hooks.finished) {
			Hooks.finished(_widget);
		}
	}
}

bool SmoothWheel::handle(
		not_null<QWheelEvent*> e,
		int pixels,
		Fn<int()> current,
		Fn<int()> max,
		Fn<void(int)> apply) {
	const auto delta = e->angleDelta();
	const auto notch = Enabled
		&& !anim::Disabled()
		&& (e->phase() == Qt::NoScrollPhase)
		&& e->pixelDelta().isNull()
		&& !delta.x()
		&& delta.y()
		&& !(delta.y() % kNotch)
		&& !(e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier))
		&& (max() > 0);
	if (!notch) {
		stop();
		return false;
	}
	_current = std::move(current);
	_max = std::move(max);
	_apply = std::move(apply);
	const auto animating = _animation.animating();
	const auto from = _current();
	if (animating && from != _lastApplied) {
		follow(from - _lastApplied);
	}
	const auto base = animating ? _target : from;
	_target = std::clamp(base + pixels, 0, _max());
	_from = from;
	_started = std::chrono::steady_clock::now();
	_lastApplied = from;
	if (!animating) {
		_animation.start();
		setGliding(true);
	}
	return true;
}

void SmoothWheel::stop() {
	_animation.stop();
	_lastApplied = -1;
	setGliding(false);
}

void SmoothWheel::follow(int shift) {
	// The content moved under the glide, like older messages loaded above
	// with the list keeping its place, so keep gliding over the same content.
	_from += shift;
	_target += shift;
}

void SmoothWheel::step() {
	if (const auto before = _current(); before != _lastApplied) {
		follow(before - _lastApplied);
	}
	const auto elapsed = std::chrono::duration<float64, std::milli>(
		std::chrono::steady_clock::now() - _started);
	const auto progress = std::clamp(
		elapsed.count() / float64(kStepTime.count()),
		0.,
		1.);
	const auto value = anim::interpolate(
		_from,
		_target,
		anim::easeOutQuint(1., progress));
	const auto max = _max();
	const auto clamped = std::clamp(value, 0, max);
	_apply(clamped);
	if (_widget && Hooks.frame) {
		Hooks.frame(_widget);
	}
	const auto actual = _current();
	if (actual != clamped) {
		follow(actual - clamped);
	}
	_lastApplied = actual;
	if (progress >= 1. || clamped != value) {
		stop();
	}
}

} // namespace Ui

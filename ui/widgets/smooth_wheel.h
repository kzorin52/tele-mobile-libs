// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "ui/effects/animations.h"

#include <chrono>

class QWheelEvent;

namespace Ui {

void SetSmoothWheelScroll(bool enabled);
[[nodiscard]] bool SmoothWheelScroll();

// Lets the app follow glides: their start, every applied frame and the end.
struct SmoothWheelHooks {
	Fn<void(not_null<QWidget*>)> started;
	Fn<void(not_null<QWidget*>)> frame;
	Fn<void(not_null<QWidget*>)> finished;
};
void SetSmoothWheelHooks(SmoothWheelHooks hooks);

// Eases mouse wheel notches like the profile does, touchpads stay as is.
class SmoothWheel final {
public:
	SmoothWheel();
	~SmoothWheel();

	void setWidget(not_null<QWidget*> widget);

	[[nodiscard]] bool handle(
		not_null<QWheelEvent*> e,
		int pixels,
		Fn<int()> current,
		Fn<int()> max,
		Fn<void(int)> apply);
	void stop();

private:
	void step();
	void follow(int shift);
	void setGliding(bool gliding);

	Animations::Basic _animation;
	QWidget *_widget = nullptr;
	bool _gliding = false;
	Fn<int()> _current;
	Fn<int()> _max;
	Fn<void(int)> _apply;
	int _from = 0;
	int _target = 0;
	int _lastApplied = -1;
	std::chrono::steady_clock::time_point _started;

};

} // namespace Ui

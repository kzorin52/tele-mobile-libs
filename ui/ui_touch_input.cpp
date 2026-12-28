// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/ui_touch_input.h"

#include "base/event_filter.h"
#include "base/platform/base_platform_haptic.h"
#include "base/qt/qt_common_adapters.h"
#include "base/unique_qptr.h"
#include "base/weak_qptr.h"
#include "ui/widgets/scroll_area.h"
#include "ui/abstract_button.h"
#include "ui/rp_widget.h"
#include "ui/ui_phone_mode.h"

#include <QtGui/QtEvents>
#include <QtGui/QWindow>
#include <QtWidgets/QApplication>

#include <cmath>

namespace Ui {
namespace {

constexpr auto kPhoneFlickLimit = 8000;
constexpr auto kPhoneFlingInterval = crl::time(8);
constexpr auto kFrameFallback = crl::time(100);
constexpr auto kFrameMinimum = crl::time(4);
constexpr auto kPhoneFlingMinimum = 24;
constexpr auto kPhoneSpeedLifetime = crl::time(60);
constexpr auto kPhoneSpeedDecay = 500.;
constexpr auto kDesktopFlingInterval = crl::time(15);
constexpr auto kDesktopCatchDelay = crl::time(40);
constexpr auto kDesktopOverscrollMultiplier = 2;
constexpr auto kPhoneBandCoefficient = 0.55;
constexpr auto kPhoneBandLimit = 0.95;
constexpr auto kDirectionStart = 2.;
constexpr auto kDirectionForced = 10.;
constexpr auto kVelocityWindow = ulong(80);

[[nodiscard]] bool SendTouchRightClick(
		not_null<QWidget*> child,
		QPoint globalPosition) {
	const auto button = [&]() -> AbstractButton* {
		for (auto now = child.get(); now; now = now->parentWidget()) {
			if (const auto button = dynamic_cast<AbstractButton*>(now)) {
				return button;
			} else if (now->isWindow()) {
				break;
			}
		}
		return nullptr;
	}();
	if (!button || !button->acceptsBoth()) {
		return false;
	}
	const auto weak = base::make_weak(button);
	const auto local = QPointF(button->mapFromGlobal(globalPosition));
	const auto send = [&](QEvent::Type type, Qt::MouseButtons buttons) {
		if (!weak) {
			return;
		}
		auto e = QMouseEvent(
			type,
			local,
			local,
			QPointF(globalPosition),
			Qt::RightButton,
			buttons,
			QGuiApplication::keyboardModifiers(),
			Qt::MouseEventSynthesizedByApplication);
		QCoreApplication::sendEvent(button, &e);
	};
	send(QEvent::MouseButtonPress, Qt::RightButton);
	send(QEvent::MouseButtonRelease, Qt::NoButton);
	return true;
}

} // namespace

int TouchFlickLimit() {
	return PhoneMode() ? kPhoneFlickLimit : kMaxScrollFlick;
}

int TouchOverscrollMultiplier() {
	return PhoneMode() ? 1 : kDesktopOverscrollMultiplier;
}

float64 TouchBand(float64 distance, float64 size) {
	return TouchBand(distance, size, kPhoneBandCoefficient);
}

float64 TouchBand(float64 distance, float64 size, float64 coefficient) {
	const auto full = std::max(size, 1.);
	return full * (1. - 1. / (distance * coefficient / full + 1.));
}

float64 TouchBandInverse(float64 shift, int size) {
	const auto full = float64(std::max(size, 1));
	const auto part = std::min(shift / full, kPhoneBandLimit);
	return (full / kPhoneBandCoefficient) * part / (1. - part);
}

crl::time TouchCatchDelay() {
	return PhoneMode() ? crl::time(0) : kDesktopCatchDelay;
}

QPoint TouchDecelerated(QPoint speed, int elapsed) {
	const auto left = std::exp(-elapsed / kPhoneSpeedDecay);
	return QPoint(int(speed.x() * left), int(speed.y() * left));
}

QPoint TouchReleaseSpeed(QPoint speed, crl::time measuredAt) {
	return (PhoneMode() && (crl::now() - measuredAt > kPhoneSpeedLifetime))
		? QPoint()
		: speed;
}

bool TouchFlingStep(QPoint speed, int *elapsed, QPoint *delta) {
	if (!PhoneMode()) {
		return true;
	}
	const auto main = std::max(std::abs(speed.x()), std::abs(speed.y()));
	if (main < kPhoneFlingMinimum) {
		*delta = QPoint();
		return true;
	}
	const auto whole = main * int64(*elapsed) / 1000;
	if (!whole) {
		return false;
	}
	const auto used = int((whole * 1000 + main - 1) / main);
	*elapsed = used;
	*delta = QPoint(
		int(speed.x() * int64(used) / 1000),
		int(speed.y() * int64(used) / 1000));
	return true;
}

std::optional<Qt::Orientation> TouchDirection(QPointF delta) {
	const auto x = std::abs(delta.x());
	const auto y = std::abs(delta.y());
	if (x * x + y * y > kDirectionForced * kDirectionForced) {
		return (x >= y) ? Qt::Horizontal : Qt::Vertical;
	} else if (y > kDirectionStart && y > 2. * x) {
		return Qt::Vertical;
	} else if (x > kDirectionStart && x > 2. * y) {
		return Qt::Horizontal;
	}
	return std::nullopt;
}

void TouchVelocity::reset() {
	_samples.clear();
}

void TouchVelocity::add(QPointF position, ulong time) {
	const auto old = [&](const Sample &sample) {
		return (sample.time + kVelocityWindow < time);
	};
	_samples.erase(
		begin(_samples),
		ranges::find_if_not(_samples, old));
	_samples.push_back({ position, time });
}

QPointF TouchVelocity::value(ulong now) const {
	if (_samples.size() < 2) {
		return {};
	}
	const auto &from = _samples.front();
	const auto &till = _samples.back();
	return (till.time > from.time && till.time + kVelocityWindow >= now)
		? ((till.position - from.position) * 1000. / (till.time - from.time))
		: QPointF();
}

void RequestDisplayFrame() {
	auto chosen = (QWindow*)nullptr;
	for (const auto window : QGuiApplication::topLevelWindows()) {
		if (window->isExposed()
			&& (!chosen || window->type() == Qt::Window)) {
			chosen = window;
			if (window->type() == Qt::Window) {
				break;
			}
		}
	}
	if (chosen) {
		chosen->requestUpdate();
	}
}

TouchFlingTimer::TouchFlingTimer(Fn<void()> callback)
: _callback(std::move(callback)) {
	_timer.setCallback([=] { frame(); });
}

void TouchFlingTimer::setCallback(Fn<void()> callback) {
	_callback = std::move(callback);
}

void TouchFlingTimer::start() {
#ifdef Q_OS_IOS
	_frames.destroy();
	_lastFrame = crl::now();
	_timer.callEach(kFrameFallback);
	crl::on_main_update_requests() | rpl::filter([=] {
		if (crl::now() - _lastFrame >= kFrameMinimum) {
			return true;
		}
		RequestDisplayFrame();
		return false;
	}) | rpl::on_next([=] {
		frame();
	}, _frames);
	RequestDisplayFrame();
#else // Q_OS_IOS
	_timer.callEach(PhoneMode()
		? kPhoneFlingInterval
		: kDesktopFlingInterval);
#endif // Q_OS_IOS
}

void TouchFlingTimer::cancel() {
	_timer.cancel();
	_frames.destroy();
}

void TouchFlingTimer::frame() {
#ifdef Q_OS_IOS
	_lastFrame = crl::now();
	_timer.callEach(kFrameFallback);
	RequestDisplayFrame();
#endif // Q_OS_IOS
	_callback();
}

void SendTouchLeave(not_null<QWidget*> widget) {
	auto e = QEvent(QEvent::Leave);
	QCoreApplication::sendEvent(widget, &e);
}

bool SendTouchHold(not_null<QWidget*> widget, QPoint globalPosition) {
	const auto window = widget->window();
	const auto child = window->childAt(window->mapFromGlobal(globalPosition));
	if (!child) {
		return false;
	}
	const auto was = QApplication::activePopupWidget();
	const auto guard = base::make_weak(child);
	auto e = QContextMenuEvent(
		QContextMenuEvent::Mouse,
		child->mapFromGlobal(globalPosition),
		globalPosition,
		QGuiApplication::keyboardModifiers());
	e.setTimestamp(crl::now());
	QCoreApplication::sendEvent(child, &e);
	const auto now = QApplication::activePopupWidget();
	auto handled = now && (now != was);
	if (!handled && guard) {
		handled = SendTouchRightClick(child, globalPosition);
	}
	if (handled) {
		base::Platform::Haptic();
	}
	return handled;
}

void CloseByOutsideTap(not_null<RpWidget*> widget, Fn<bool()> close) {
	struct State {
		QPointer<QObject> filter;
		bool swallowing = false;
	};
	const auto state = widget->lifetime().make_state<State>();
	const auto outside = [=](QPointF global) {
		return !QApplication::activePopupWidget()
			&& !widget->rect().contains(
				widget->mapFromGlobal(global.toPoint()));
	};
	const auto closed = [=](QPointF global) {
		if (!outside(global) || !close()) {
			return false;
		}
		auto under = QApplication::widgetAt(global.toPoint());
		while (under && !under->testAttribute(Qt::WA_InputMethodEnabled)) {
			under = under->parentWidget();
		}
		return !under;
	};
	const auto filter = [=](not_null<QEvent*> e) {
		const auto type = e->type();
		const auto touch = (type == QEvent::TouchBegin)
			|| (type == QEvent::TouchUpdate)
			|| (type == QEvent::TouchEnd);
		const auto mouse = (type == QEvent::MouseButtonPress)
			|| (type == QEvent::MouseMove)
			|| (type == QEvent::MouseButtonRelease);
		if (!touch && !mouse) {
			return base::EventFilterResult::Continue;
		}
		if (type == QEvent::TouchBegin) {
			const auto &points = static_cast<QTouchEvent*>(
				e.get())->touchPoints();
			state->swallowing = !points.isEmpty()
				&& closed(points.front().screenPos());
		} else if (type == QEvent::MouseButtonPress) {
			state->swallowing = closed(
				static_cast<QMouseEvent*>(e.get())->globalPos());
		}
		const auto swallow = state->swallowing;
		if (type == QEvent::TouchEnd || type == QEvent::MouseButtonRelease) {
			state->swallowing = false;
		}
		if (!swallow) {
			return base::EventFilterResult::Continue;
		}
		e->accept();
		return base::EventFilterResult::Cancel;
	};
	widget->shownValue() | rpl::on_next([=](bool shown) {
		if (const auto was = base::take(state->filter).data()) {
			was->deleteLater();
		}
		state->swallowing = false;
		if (shown) {
			state->filter = base::install_event_filter(
				widget,
				QCoreApplication::instance(),
				filter).get();
		}
	}, widget->lifetime());
}

namespace {

[[nodiscard]] QWidget *OfferTouch(
		not_null<QWidget*> widget,
		not_null<QTouchEvent*> e,
		QPointF start) {
	const auto parent = widget->isWindow()
		? nullptr
		: widget->parentWidget();
	if (!parent) {
		return nullptr;
	}
	auto begin = QTouchEvent(
		QEvent::TouchBegin,
		e->pointingDevice(),
		e->modifiers(),
		{ QEventPoint(
			e->points().front().id(),
			QEventPoint::State::Pressed,
			parent->window()->mapFromGlobal(start),
			start) });
	begin.setTimestamp(e->timestamp());
	const auto weak = QPointer<QWidget>(parent);
	QCoreApplication::sendEvent(parent, &begin);
	for (auto taker = weak.data(); taker; taker = taker->parentWidget()) {
		if (taker->testAttribute(Qt::WA_WState_AcceptedTouchBeginEvent)) {
			return taker;
		} else if (taker->isWindow()) {
			break;
		}
	}
	return nullptr;
}

void SetupTouchAsMouse(
		not_null<RpWidget*> widget,
		Fn<bool()> horizontal) {
	struct State {
		QPointF start;
		QPointF last;
		QPointer<QWidget> taker;
		bool waiting = false;
		bool pressed = false;
		bool given = false;
	};
	const auto state = widget->lifetime().make_state<State>();
	widget->setAttribute(Qt::WA_AcceptTouchEvents);
	base::install_event_filter(widget, [=](not_null<QEvent*> e) {
		const auto type = e->type();
		if (type != QEvent::TouchBegin
			&& type != QEvent::TouchUpdate
			&& type != QEvent::TouchEnd
			&& type != QEvent::TouchCancel) {
			return base::EventFilterResult::Continue;
		}
		const auto &points = static_cast<QTouchEvent*>(
			e.get())->touchPoints();
		if (type != QEvent::TouchCancel && !points.isEmpty()) {
			state->last = points.front().screenPos();
		}
		const auto global = state->last;
		const auto sendAt = [&](
				QPointF global,
				QEvent::Type type,
				Qt::MouseButton button) {
			const auto local = QPointF(
				widget->mapFromGlobal(global.toPoint()));
			auto mouse = QMouseEvent(
				type,
				local,
				local,
				global,
				button,
				(type == QEvent::MouseButtonRelease
					? Qt::NoButton
					: Qt::LeftButton),
				Qt::NoModifier,
				Qt::MouseEventSynthesizedByApplication);
			QCoreApplication::sendEvent(widget, &mouse);
		};
		const auto send = [&](QEvent::Type type, Qt::MouseButton button) {
			sendAt(global, type, button);
		};
		const auto forward = [&] {
			if (const auto taker = state->taker.data()) {
				const auto touch = static_cast<QTouchEvent*>(e.get());
				auto copy = QTouchEvent(
					type,
					touch->pointingDevice(),
					touch->modifiers(),
					touch->points());
				copy.setTimestamp(touch->timestamp());
				QCoreApplication::sendEvent(taker, &copy);
			}
		};
		e->accept();
		if (type == QEvent::TouchBegin) {
			state->given = false;
			state->taker = nullptr;
			state->start = global;
			state->waiting = (horizontal != nullptr);
			if (state->waiting) {
				return base::EventFilterResult::Cancel;
			}
			state->pressed = true;
			send(QEvent::MouseButtonPress, Qt::LeftButton);
		} else if (state->given) {
			if (type != QEvent::TouchUpdate) {
				state->given = false;
			}
			forward();
			return base::EventFilterResult::Cancel;
		} else if (state->waiting) {
			if (type == QEvent::TouchCancel) {
				state->waiting = false;
				return base::EventFilterResult::Cancel;
			}
			const auto delta = global - state->start;
			const auto moved = (delta.manhattanLength()
				>= QApplication::startDragDistance());
			const auto sideways = std::abs(delta.x()) > std::abs(delta.y());
			if (moved && sideways != horizontal()) {
				if (type == QEvent::TouchUpdate) {
					const auto weak = base::make_weak(widget.get());
					const auto taker = OfferTouch(
						widget,
						static_cast<QTouchEvent*>(e.get()),
						state->start);
					if (weak && taker) {
						state->waiting = false;
						state->given = true;
						state->taker = taker;
						forward();
					}
				} else {
					state->waiting = false;
				}
				return base::EventFilterResult::Cancel;
			} else if (!moved && type == QEvent::TouchUpdate) {
				return base::EventFilterResult::Cancel;
			}
			state->waiting = false;
			state->pressed = (type == QEvent::TouchUpdate);
			const auto weak = base::make_weak(widget.get());
			sendAt(state->start, QEvent::MouseButtonPress, Qt::LeftButton);
			if (weak && moved) {
				send(QEvent::MouseMove, Qt::NoButton);
			}
			if (weak && type == QEvent::TouchEnd) {
				send(QEvent::MouseButtonRelease, Qt::LeftButton);
				if (weak) {
					SendTouchLeave(widget);
				}
			}
			return base::EventFilterResult::Cancel;
		} else if (!state->pressed) {
			return base::EventFilterResult::Cancel;
		} else if (type == QEvent::TouchUpdate) {
			send(QEvent::MouseMove, Qt::NoButton);
		} else {
			state->pressed = false;
			const auto weak = base::make_weak(widget.get());
			send(QEvent::MouseButtonRelease, Qt::LeftButton);
			if (weak) {
				SendTouchLeave(widget);
			}
		}
		return base::EventFilterResult::Cancel;
	});
}

} // namespace

void HandleTouchAsMouse(not_null<RpWidget*> widget) {
	SetupTouchAsMouse(widget, nullptr);
}

void HandleSliderTouch(
		not_null<RpWidget*> widget,
		Fn<bool()> horizontal) {
	SetupTouchAsMouse(widget, std::move(horizontal));
}

} // namespace Ui

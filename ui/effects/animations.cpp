// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/effects/animations.h"

#include "base/invoke_queued.h"
#include "ui/ui_touch_input.h"
#include "ui/platform/ui_platform_utility.h"
#include "ui/ui_utility.h"

#include "styles/style_basic.h"

#include <QtCore/QPointer>

#include <crl/crl_on_main.h>
#include <crl/crl.h>
#include <rpl/filter.h>
#include <range/v3/algorithm/remove_if.hpp>
#include <range/v3/algorithm/remove.hpp>
#include <range/v3/algorithm/find.hpp>
#include <range/v3/algorithm/any_of.hpp>

#include <cmath>

namespace Ui {
namespace Animations {
namespace {

constexpr auto kAnimationTick = crl::time(1000) / st::universalDuration;
constexpr auto kIgnoreUpdatesTimeout = crl::time(4);
#ifdef Q_OS_IOS
constexpr auto kFrameFallback = crl::time(100);
#endif // Q_OS_IOS
constexpr auto kIgnoreRefreshedUpdatesTimeout = crl::time(20);
constexpr auto kRefreshTimeout = crl::time(40);
constexpr auto kStartingDuration = crl::time(32);
constexpr auto kStartingMaxStep = crl::time(20);

Manager *ManagerInstance = nullptr;
bool ScheduleWithInvokeQueued = false;
struct HighRate {
	const Basic *animation = nullptr;
	float64 tick = 0.;
};
std::vector<HighRate> HighRates;
float64 HighRateNext = 0.;
crl::time NormalLast = 0;

[[nodiscard]] float64 HighRateTick() {
	auto result = 0.;
	for (const auto &entry : HighRates) {
		if (result == 0. || entry.tick < result) {
			result = entry.tick;
		}
	}
	return result;
}

[[nodiscard]] bool IsHighRate(const Basic *animation) {
	return ranges::any_of(HighRates, [&](const HighRate &entry) {
		return (entry.animation == animation);
	});
}

} // namespace

void Basic::start() {
	Expects(ManagerInstance != nullptr);

	if (animating()) {
		restart();
	} else {
		ManagerInstance->start(this);
	}
}

void Basic::stop() {
	Expects(ManagerInstance != nullptr);

	if (animating()) {
		ManagerInstance->stop(this);
	}
}

void Basic::sleepTill(crl::time when) {
	Expects(ManagerInstance != nullptr);

	if (!animating() || _sleepTill == when) {
		return;
	}
	_sleepTill = when;
	if (!ManagerInstance->_updating) {
		ManagerInstance->schedule();
	}
}

void Basic::restart() {
	Expects(_started >= 0);

	const auto slept = (_sleepTill != 0);
	_started = crl::now();
	sleepTill(0);
	if (slept) {
		ManagerInstance->_forceImmediateUpdate = true;
	}

	Ensures(_started >= 0);
}

void Basic::skipBusyTime(crl::time lastUpdateTime, crl::time now) {
	if (_started > lastUpdateTime) {
		_started = std::max(_started, now - kAnimationTick);
	} else if (lastUpdateTime - _started < kStartingDuration) {
		const auto step = now - lastUpdateTime;
		_started += std::max(step - kStartingMaxStep, crl::time(0));
	}
}

void Basic::markStarted() {
	Expects(_started < 0);

	_started = crl::now();
	_sleepTill = 0;

	Ensures(_started >= 0);
}

void Basic::markStopped() {
	Expects(_started >= 0);

	_started = -1;
}

Manager::Manager()
: _refreshTicker(Platform::CreateRefreshTicker([=](crl::time now) {
	refreshed(now);
})) {
	Expects(ManagerInstance == nullptr);

	ManagerInstance = this;

	crl::on_main_update_requests(
	) | rpl::filter([=] {
		const auto timeout = _refreshTicking
			? kIgnoreRefreshedUpdatesTimeout
			: kIgnoreUpdatesTimeout;
		if (_lastUpdateTime + timeout < crl::now()) {
			return true;
		}
#ifdef Q_OS_IOS
		if (!_active.empty() && !sleepingTill()) {
			RequestDisplayFrame();
		}
#endif // Q_OS_IOS
		return false;
	}) | rpl::on_next([=] {
		update();
	}, _lifetime);
}

Manager::~Manager() {
	Expects(ManagerInstance == this);
	Expects(_active.empty());
	Expects(_starting.empty());

	ManagerInstance = nullptr;
}

void Manager::start(not_null<Basic*> animation) {
	_forceImmediateUpdate = true;
	if (_updating) {
		_starting.emplace_back(animation.get());
	} else {
		schedule();
		_active.emplace_back(animation.get());
	}
}

void Manager::stop(not_null<Basic*> animation) {
	if (empty(_active) && empty(_starting)) {
		return;
	}
	const auto value = animation.get();
	const auto proj = &ActiveBasicPointer::get;
	auto &list = _updating ? _starting : _active;
	list.erase(ranges::remove(list, value, proj), end(list));

	if (_updating) {
		const auto i = ranges::find(_active, value, proj);
		if (i != end(_active)) {
			*i = nullptr;
			_removedWhileUpdating = true;
		}
	} else if (empty(_active)) {
		stopTimer();
	}
}

void Manager::update() {
	update(crl::now());
}

void Manager::refreshed(crl::time now) {
	const auto late = (crl::now() - now > kAnimationTick);
	update(late ? crl::now() : std::max(now, _lastUpdateTime));
}

void Manager::update(crl::time now) {
	if (_active.empty() || _updating || _scheduled) {
		return;
	}
	if (_forceImmediateUpdate) {
		_forceImmediateUpdate = false;
	}
	const auto high = HighRateTick();
	// Others step on the high tick nearest to their usual one.
	const auto all = (high == 0.)
		|| (now - NormalLast >= float64(kAnimationTick) - high / 2.);
	if (all) {
		NormalLast = now;
	}
	// High rate animations step only on their own ticks, so updates
	// requested by repaints don't make their frames uneven.
	const auto highDue = (high > 0.)
		&& (float64(now) + 0.5 >= HighRateNext);
	if (highDue) {
		// The next tick keeps the phase: after a late tick it comes at the
		// first boundary after now, not a whole tick after the late one.
		const auto behind = float64(now) - HighRateNext;
		HighRateNext += (behind >= 0.)
			? ((std::floor(behind / high) + 1.) * high)
			: high;
	}
	schedule();

	_updating = true;
	const auto guard = gsl::finally([&] { _updating = false; });

	const auto lastUpdateTime = std::exchange(_lastUpdateTime, now);
	for (const auto &element : _active) {
		if (!element.get()->_sleepTill) {
			element.get()->skipBusyTime(lastUpdateTime, now);
		}
	}
	const auto isFinished = [&](const ActiveBasicPointer &element) {
		const auto raw = element.get();
		if (raw && raw->_sleepTill > now) {
			return false;
		}
		if (high > 0.
			&& !(IsHighRate(element.get()) ? highDue : all)) {
			return false;
		}
		return !element.call(now);
	};
	_active.erase(ranges::remove_if(_active, isFinished), end(_active));

	if (_removedWhileUpdating) {
		_removedWhileUpdating = false;
		const auto proj = &ActiveBasicPointer::get;
		_active.erase(ranges::remove(_active, nullptr, proj), end(_active));
	}

	if (!empty(_starting)) {
		_active.insert(
			end(_active),
			std::make_move_iterator(begin(_starting)),
			std::make_move_iterator(end(_starting)));
		_starting.clear();
	}
}

crl::time Manager::sleepingTill() const {
	auto result = crl::time(0);
	for (const auto &element : _active) {
		const auto raw = element.get();
		if (!raw) {
			continue;
		} else if (!raw->_sleepTill) {
			return 0;
		} else if (!result || raw->_sleepTill < result) {
			result = raw->_sleepTill;
		}
	}
	return result;
}

void Manager::updateQueued() {
	Expects(_timerId == 0);

	_timerId = -1;
	InvokeQueued(delayedCallGuard(), [=] {
		Expects(_timerId < 0);

		_timerId = 0;
		update();
	});
}

void Manager::schedule() {
	if (_scheduled || _timerId < 0) {
		return;
	}
	stopTimer();

	_scheduled = true;
	const auto callback = [=] {
		_scheduled = false;
		if (_active.empty()) {
			return;
		}
		_refreshTicking = !_forceImmediateUpdate
			&& (HighRateTick() == 0.)
			&& _refreshTicker
			&& _refreshTicker->working();
		if (_forceImmediateUpdate) {
			_forceImmediateUpdate = false;
			updateQueued();
		} else if (const auto till = sleepingTill()) {
			const auto wait = till - crl::now();
			if (wait > 0) {
				_timerId = startTimer(wait, Qt::PreciseTimer);
			} else {
				updateQueued();
			}
		} else if (HighRateTick() > 0.) {
			const auto wait = HighRateNext - float64(crl::now());
			if (wait >= 0.5) {
				_timerId = startTimer(
					crl::time(wait + 0.5),
					Qt::PreciseTimer);
			} else {
				updateQueued();
			}
#ifdef Q_OS_IOS
		} else {
			_timerId = startTimer(kFrameFallback, Qt::PreciseTimer);
			RequestDisplayFrame();
		}
#else // Q_OS_IOS
		} else if (_refreshTicking) {
			_refreshTicker->request();
			_timerId = startTimer(kRefreshTimeout, Qt::PreciseTimer);
		} else {
			const auto next = _lastUpdateTime + kAnimationTick;
			const auto now = crl::now();
			if (now < next) {
				_timerId = startTimer(next - now, Qt::PreciseTimer);
			} else {
				updateQueued();
			}
		}
#endif // Q_OS_IOS
	};
	if (!ScheduleWithInvokeQueued) [[likely]] {
		PostponeCall(delayedCallGuard(), callback);
	} else {
		InvokeQueued(delayedCallGuard(), callback);
	}
}

not_null<const QObject*> Manager::delayedCallGuard() const {
	return static_cast<const QObject*>(this);
}

void Manager::stopTimer() {
	if (_timerId > 0) {
		killTimer(base::take(_timerId));
	}
}

void Manager::timerEvent(QTimerEvent *e) {
	update();
}

void Manager::SetScheduleWithInvokeQueued(bool value) {
	ScheduleWithInvokeQueued = value;
}

void Manager::SetHighRate(not_null<const Basic*> animation, float64 rate) {
	ClearHighRate(animation);
	if (rate <= 0.) {
		return;
	}
	const auto tick = 1000. / rate;
	if (tick < float64(kAnimationTick)) {
		HighRates.push_back({ .animation = animation.get(), .tick = tick });
	}
}

void Manager::ClearHighRate(not_null<const Basic*> animation) {
	HighRates.erase(ranges::remove(
		HighRates,
		animation.get(),
		&HighRate::animation), end(HighRates));
}

} // namespace Animations
} // namespace Ui

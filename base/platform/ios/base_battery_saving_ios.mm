// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "base/battery_saving.h"

#include "base/weak_ptr.h"

#include <crl/crl_on_main.h>

#include <Foundation/Foundation.h>

namespace base::Platform {
namespace {

class BatterySaving final
	: public AbstractBatterySaving
	, public base::has_weak_ptr {
public:
	explicit BatterySaving(Fn<void()> changedCallback);
	~BatterySaving();

	std::optional<bool> enabled() const override;

private:
	id _observer = nil;

};

BatterySaving::BatterySaving(Fn<void()> changedCallback) {
	const auto weak = base::make_weak(this);
	_observer = [[[NSNotificationCenter defaultCenter]
		addObserverForName:NSProcessInfoPowerStateDidChangeNotification
		object:nil
		queue:nil
		usingBlock:^(NSNotification *) {
			crl::on_main(weak, changedCallback);
		}] retain];
}

BatterySaving::~BatterySaving() {
	[[NSNotificationCenter defaultCenter] removeObserver:_observer];
	[_observer release];
}

std::optional<bool> BatterySaving::enabled() const {
	return ([[NSProcessInfo processInfo] isLowPowerModeEnabled] == YES);
}

} // namespace

std::unique_ptr<AbstractBatterySaving> CreateBatterySaving(
		Fn<void()> changedCallback) {
	return std::make_unique<BatterySaving>(std::move(changedCallback));
}

} // namespace base::Platform

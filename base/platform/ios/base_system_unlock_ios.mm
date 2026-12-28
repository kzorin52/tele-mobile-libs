// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "base/system_unlock.h"

#include "base/platform/ios/base_utilities_ios.h"

#include <LocalAuthentication/LocalAuthentication.h>

namespace base {
namespace {

[[nodiscard]] bool Available(LAContext *context, LAPolicy policy) {
	return [context canEvaluatePolicy:policy error:nil];
}

[[nodiscard]] SystemUnlockAvailability LookupAvailability(
		bool lookupDetails) {
	LAContext *context = [[LAContext alloc] init];
	const auto result = SystemUnlockAvailability{
		.known = true,
		.available = Available(
			context,
			LAPolicyDeviceOwnerAuthentication),
		.withBiometrics = lookupDetails && Available(
			context,
			LAPolicyDeviceOwnerAuthenticationWithBiometrics),
	};
	[context release];
	return result;
}

} // namespace

rpl::producer<SystemUnlockAvailability> SystemUnlockStatus(
		bool lookupDetails) {
	static auto result = rpl::variable<SystemUnlockAvailability>();

	auto refreshed = LookupAvailability(lookupDetails);
	if (!lookupDetails) {
		const auto now = result.current();
		refreshed.withBiometrics = now.available && now.withBiometrics;
	}
	result = refreshed;

	return result.value();
}

void SuggestSystemUnlock(
		not_null<QWidget*> parent,
		const QString &text,
		Fn<void(SystemUnlockResult)> done) {
	LAContext *context = [[[LAContext alloc] init] autorelease];
	NSString *reason = ::Platform::Q2NSString(text);
	if (!Available(context, LAPolicyDeviceOwnerAuthentication)) {
		done(SystemUnlockResult::Cancelled);
		return;
	}
	[context
		evaluatePolicy:LAPolicyDeviceOwnerAuthentication
		localizedReason:reason
		reply:^(BOOL success, NSError *error) {
			[context invalidate];
			if (success) {
				done(SystemUnlockResult::Success);
			} else if (error.code == LAErrorBiometryLockout) {
				done(SystemUnlockResult::FloodError);
			} else {
				done(SystemUnlockResult::Cancelled);
			}
		}];
}

} // namespace base

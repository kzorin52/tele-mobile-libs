// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "base/platform/base_platform_power_save_blocker.h"

#include <crl/crl_on_main.h>

#include <QtGui/QWindow>

#include <UIKit/UIKit.h>

namespace base::Platform {
namespace {

void SetIdleTimerDisabled(PowerSaveBlockType type, bool disabled) {
	if (type != PowerSaveBlockType::PreventDisplaySleep) {
		return;
	}
	crl::on_main([=] {
		[UIApplication sharedApplication].idleTimerDisabled = disabled;
	});
}

} // namespace

void BlockPowerSave(
		PowerSaveBlockType type,
		const QString &description,
		QPointer<QWindow> window) {
	SetIdleTimerDisabled(type, true);
}

void UnblockPowerSave(PowerSaveBlockType type, QPointer<QWindow> window) {
	SetIdleTimerDisabled(type, false);
}

} // namespace base::Platform

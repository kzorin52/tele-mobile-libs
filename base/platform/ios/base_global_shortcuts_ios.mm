// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "base/platform/base_platform_global_shortcuts.h"

namespace base::Platform::GlobalShortcuts {

bool Available() {
	return false;
}

bool Allowed() {
	return false;
}

void Start(Fn<void(GlobalShortcutKeyGeneric descriptor, bool down)> process) {
}

void Stop() {
}

QString KeyName(GlobalShortcutKeyGeneric descriptor) {
	return QString();
}

bool IsToggleFullScreenKey(not_null<QKeyEvent*> e) {
	return false;
}

} // namespace base::Platform::GlobalShortcuts

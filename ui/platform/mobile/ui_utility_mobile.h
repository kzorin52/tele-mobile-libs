// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "ui/platform/ui_platform_utility.h"

#include <QtCore/QPoint>
#include <QtWidgets/QWidget>

namespace Ui {
namespace Platform {

inline bool IsMaximizedNatively(not_null<QWidget*> window) {
	return window->isMaximized();
}

inline bool TranslucentWindowsSupported() {
	return true;
}

inline void InitOnTopPanel(not_null<QWidget*> panel) {
}

inline void DeInitOnTopPanel(not_null<QWidget*> panel) {
}

inline void ReInitOnTopPanel(not_null<QWidget*> panel) {
}

inline void ShowOverAll(not_null<QWidget*> widget, bool canFocus) {
}

inline void IgnoreAllActivation(not_null<QWidget*> widget) {
}

inline void ClearTransientParent(not_null<QWidget*> widget) {
}

inline void SetForeignTransientParent(
		not_null<QWidget*> widget,
		const ForeignParent &parent) {
}

inline void AcceptAllMouseInput(not_null<QWidget*> widget) {
}

inline void KeepOnCurrentSpace(not_null<QWidget*> widget) {
}

inline void DisableSystemWindowResize(not_null<QWidget*> widget, QSize ratio) {
}

inline constexpr bool UseMainQueueGeneric() {
	return true;
}

inline void DrainMainQueue() {
}

inline bool WindowMarginsSupported() {
	return false;
}

inline void SetWindowMargins(not_null<QWidget*> widget, const QMargins &margins) {
}

inline void ShowWindowMenu(not_null<QWidget*> widget, const QPoint &point) {
}

inline void FixPopupMenuNativeEmojiPopup(not_null<PopupMenu*> menu) {
}

inline SystemTextReplaceResult FindSystemTextReplace(const QString &) {
	return {};
}

inline std::unique_ptr<RefreshTicker> CreateRefreshTicker(
		Fn<void(crl::time)>) {
	return nullptr;
}

} // namespace Platform
} // namespace Ui

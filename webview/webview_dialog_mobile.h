// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "base/unique_qptr.h"
#include "webview/webview_dialog.h"

namespace Ui {
class RpWidget;
} // namespace Ui

namespace Webview {

struct MobilePopup {
	base::unique_qptr<Ui::RpWidget> widget;
	Fn<void()> hide;
};

[[nodiscard]] MobilePopup ShowMobilePopup(
	const PopupArgs &args,
	not_null<PopupResult*> result,
	Fn<void()> closed);

} // namespace Webview

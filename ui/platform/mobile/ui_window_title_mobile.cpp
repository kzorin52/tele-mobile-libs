// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/platform/mobile/ui_window_title_mobile.h"

namespace Ui::Platform {

std::shared_ptr<TitleControlsLayout> TitleControlsLayout::Create() {
	return std::shared_ptr<TitleControlsLayout>(
		new TitleControlsLayout(TitleLayout()));
}

} // namespace Ui::Platform

// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "ui/platform/ui_platform_window.h"

namespace Ui::Platform {

class WindowHelper final : public BasicWindowHelper {
public:
	explicit WindowHelper(not_null<RpWidget*> window);

	not_null<RpWidget*> body() override;
	QMargins frameMargins() override;
	void setMinimumSize(QSize size) override;
	void setFixedSize(QSize size) override;
	void setStaysOnTop(bool enabled) override;
	void setGeometry(QRect rect) override;
	void showNormal() override;

private:
	void setupBodyTitleAreaEvents() override;

	void fillScreen();
	void enforceFilledState();

	const not_null<RpWidget*> _body;

};

} // namespace Ui::Platform

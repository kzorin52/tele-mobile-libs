// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "base/basic_types.h"

#include <rpl/producer.h>

#include <QtCore/QMargins>

class QWidget;
class QWindow;

namespace Ui::Platform {

[[nodiscard]] rpl::producer<QMargins> SafeAreaInsetsValue(
	not_null<QWidget*> window);
[[nodiscard]] rpl::producer<int> KeyboardHeightValue();

#ifdef Q_OS_IOS
[[nodiscard]] int StatusBarHeight(not_null<QWindow*> window);
#endif // Q_OS_IOS

} // namespace Ui::Platform

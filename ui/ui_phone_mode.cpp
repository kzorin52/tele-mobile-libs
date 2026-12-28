// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/ui_phone_mode.h"

#include "styles/style_layers.h"

#include <rpl/variable.h>

#include <QtWidgets/QWidget>

namespace Ui {
namespace {

#ifdef Q_OS_IOS
bool PhoneModeEnabled = true;
#else // Q_OS_IOS
bool PhoneModeEnabled = false;
#endif // Q_OS_IOS

QSize PhoneViewportNow;

[[nodiscard]] rpl::variable<QMargins> &PhoneInsetsNow() {
	static auto result = rpl::variable<QMargins>();
	return result;
}

[[nodiscard]] rpl::variable<int> &PhoneEdgeNow() {
	static auto result = rpl::variable<int>();
	return result;
}

} // namespace

void SetPhoneMode(bool enabled) {
	PhoneModeEnabled = enabled;
}

bool PhoneMode() {
	return PhoneModeEnabled;
}

void SetPhoneInsets(QMargins insets, int edge) {
	PhoneEdgeNow() = edge;
	PhoneInsetsNow() = insets;
}

QMargins PhoneInsets() {
	return PhoneModeEnabled ? PhoneInsetsNow().current() : QMargins();
}

rpl::producer<QMargins> PhoneInsetsValue() {
	return PhoneInsetsNow().value();
}

QRect PhoneAvailableGeometry(const QWidget *inside, QRect screen) {
	if (!PhoneModeEnabled || !inside) {
		return screen;
	}
	auto window = inside->window();
	while (window->windowType() == Qt::Popup && window->parentWidget()) {
		window = window->parentWidget()->window();
	}
	return QRect(window->mapToGlobal(QPoint()), window->size())
		.marginsRemoved(PhoneInsets())
		.intersected(screen);
}

int PhoneEdge() {
	return PhoneEdgeNow().current();
}

rpl::producer<int> PhoneEdgeValue() {
	return PhoneEdgeNow().value();
}

int PhoneBarSkip() {
	return PhoneEdge() * 3 / 5;
}

int PhoneEdgeOverlap(not_null<const QWidget*> widget) {
	const auto edge = PhoneEdge();
	if (!edge) {
		return 0;
	}
	const auto window = widget->window();
	const auto bottom = widget->mapTo(window, QPoint(0, widget->height()));
	return std::clamp(edge - (window->height() - bottom.y()), 0, edge);
}

void SetPhoneViewport(QSize size) {
	PhoneViewportNow = size;
}

QSize PhoneViewport() {
	return PhoneViewportNow;
}

int PhoneBoxWidth(int width) {
	if (!PhoneModeEnabled || PhoneViewportNow.isEmpty()) {
		return width;
	}
	const auto side = std::min(
		PhoneViewportNow.width(),
		PhoneViewportNow.height());
	return std::min(width, side - 2 * st::defaultBox.margin.top());
}

} // namespace Ui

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
#include <QtCore/QRect>
#include <QtCore/QSize>

class QWidget;

namespace Ui {

void SetPhoneMode(bool enabled);
[[nodiscard]] bool PhoneMode();

void SetPhoneInsets(QMargins insets, int edge);
[[nodiscard]] QMargins PhoneInsets();
[[nodiscard]] rpl::producer<QMargins> PhoneInsetsValue();
[[nodiscard]] QRect PhoneAvailableGeometry(
	const QWidget *inside,
	QRect screen);

[[nodiscard]] int PhoneEdge();
[[nodiscard]] rpl::producer<int> PhoneEdgeValue();
[[nodiscard]] int PhoneBarSkip();
[[nodiscard]] int PhoneEdgeOverlap(not_null<const QWidget*> widget);

void SetPhoneViewport(QSize size);
[[nodiscard]] QSize PhoneViewport();
[[nodiscard]] int PhoneBoxWidth(int width);

} // namespace Ui

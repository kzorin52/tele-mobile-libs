// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

namespace Ui {

void PaintCachedEllipse(QPainter &p, QRect rect, const QColor &color);
void PaintCachedVerticalBar(
	QPainter &p,
	QRect rect,
	float64 radius,
	const QColor &color);

void ClearCachedShapes();

} // namespace Ui

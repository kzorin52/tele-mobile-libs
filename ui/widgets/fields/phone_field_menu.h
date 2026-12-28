// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "base/basic_types.h"

class QMenu;
class QTextEdit;

namespace Ui {

void MovePhoneFieldCursor(not_null<QTextEdit*> edit, QPoint position);
void AddPhoneFieldSelect(
	not_null<QTextEdit*> edit,
	not_null<QMenu*> menu,
	QPoint position,
	Fn<void()> selected);
void TidyPhoneFieldMenu(not_null<QMenu*> menu);

} // namespace Ui

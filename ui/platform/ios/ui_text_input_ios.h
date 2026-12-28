// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "base/basic_types.h"

class QTextEdit;
class QWidget;

namespace Ui::Platform {

void TrackTextInputPosition(not_null<QWidget*> input);
void SetupTextEditTouch(not_null<QTextEdit*> edit);

} // namespace Ui::Platform

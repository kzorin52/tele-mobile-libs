// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "base/unique_qptr.h"

namespace style {
struct PopupMenu;
} // namespace style

namespace Ui {
class DropdownMenu;
class PopupMenu;
} // namespace Ui

namespace Ui::Menu {

struct MenuCallback;

[[nodiscard]] MenuCallback CreateAddActionCallback(
	not_null<Ui::PopupMenu*> menu);
[[nodiscard]] MenuCallback CreateAddActionCallback(
	not_null<Ui::DropdownMenu*> menu);
[[nodiscard]] MenuCallback CreateAddActionCallback(
	const base::unique_qptr<Ui::PopupMenu> &menu);

[[nodiscard]] bool FillsAnyActions(
	not_null<QWidget*> parent,
	const style::PopupMenu &st,
	Fn<void(const MenuCallback&)> fill);

} // namespace Ui::Menu

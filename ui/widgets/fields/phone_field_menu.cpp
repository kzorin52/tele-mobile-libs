// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/widgets/fields/phone_field_menu.h"

#include "ui/integration.h"

#include <QtGui/QTextCursor>
#include <QtWidgets/QMenu>
#include <QtWidgets/QTextEdit>

namespace Ui {
namespace {

[[nodiscard]] QTextCursor WordAt(not_null<QTextEdit*> edit, QPoint position) {
	auto result = edit->cursorForPosition(position);
	result.select(QTextCursor::WordUnderCursor);
	return result;
}

} // namespace

void MovePhoneFieldCursor(not_null<QTextEdit*> edit, QPoint position) {
	if (!edit->textCursor().hasSelection()) {
		edit->setTextCursor(edit->cursorForPosition(position));
	}
}

void AddPhoneFieldSelect(
		not_null<QTextEdit*> edit,
		not_null<QMenu*> menu,
		QPoint position,
		Fn<void()> selected) {
	if (edit->textCursor().hasSelection()
		|| !WordAt(edit, position).hasSelection()) {
		return;
	}
	const auto action = new QAction(
		Integration::Instance().phraseContextSelect(),
		menu);
	action->setObjectName(u"select-word"_q);
	QObject::connect(action, &QAction::triggered, edit, [=] {
		edit->setTextCursor(WordAt(edit, position));
		selected();
	});
	const auto actions = menu->actions();
	const auto i = ranges::find(
		actions,
		u"select-all"_q,
		&QAction::objectName);
	menu->insertAction((i != actions.end()) ? *i : nullptr, action);
}

void TidyPhoneFieldMenu(not_null<QMenu*> menu) {
	auto separator = (QAction*)nullptr;
	auto filled = false;
	for (const auto action : menu->actions()) {
		if (action->isSeparator()) {
			menu->removeAction(action);
			if (filled && !separator) {
				separator = action;
			}
			continue;
		} else if (!action->isEnabled()) {
			menu->removeAction(action);
			continue;
		}
		if (separator) {
			menu->insertAction(action, separator);
			separator = nullptr;
		}
		filled = true;
		action->setText(action->text().section('\t', 0, 0));
		action->setShortcut(QKeySequence());
		if (const auto submenu = action->menu()) {
			TidyPhoneFieldMenu(submenu);
		}
	}
}

} // namespace Ui

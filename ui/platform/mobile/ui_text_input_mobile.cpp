// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/platform/mobile/ui_text_input_mobile.h"

#include <QtCore/QPointer>
#include <QtGui/QInputMethod>
#include <QtGui/QTransform>
#include <QtGui/QtEvents>
#include <QtWidgets/QApplication>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QTextEdit>

namespace Ui::Platform {
namespace {

crl::time LastPressed = 0;

[[nodiscard]] bool TapMenu(not_null<QEvent*> e) {
	return (e->type() == QEvent::ContextMenu)
		&& (static_cast<QContextMenuEvent*>(e.get())->reason()
			== QContextMenuEvent::Keyboard)
		&& (crl::now() - LastPressed < QApplication::startDragTime());
}

class PositionTracker final : public QObject {
public:
	explicit PositionTracker(not_null<QWidget*> input);

protected:
	bool eventFilter(QObject *object, QEvent *event) override;

private:
	void watchAncestors();
	void unwatchAncestors();
	void refresh();

	const not_null<QWidget*> _input;
	std::vector<QPointer<QWidget>> _ancestors;

};

class TouchFilter final : public QObject {
public:
	explicit TouchFilter(not_null<QTextEdit*> edit);

protected:
	bool eventFilter(QObject *object, QEvent *event) override;

private:
	[[nodiscard]] bool pressed(not_null<QMouseEvent*> e);
	[[nodiscard]] bool moved(not_null<QMouseEvent*> e);
	[[nodiscard]] bool released(not_null<QMouseEvent*> e);

	const not_null<QTextEdit*> _edit;
	std::unique_ptr<QMouseEvent> _press;
	int _scrollFrom = 0;
	bool _dragging = false;
	bool _replaying = false;

};

PositionTracker::PositionTracker(not_null<QWidget*> input)
: QObject(input)
, _input(input) {
	input->installEventFilter(this);
}

bool PositionTracker::eventFilter(QObject *object, QEvent *event) {
	const auto type = event->type();
	if (object != _input.get()) {
		if (type == QEvent::Move) {
			refresh();
		}
	} else if (type == QEvent::FocusIn) {
		watchAncestors();
	} else if (type == QEvent::FocusOut) {
		unwatchAncestors();
	} else if (type == QEvent::MouseButtonPress) {
		LastPressed = crl::now();
	} else if (TapMenu(event)) {
		event->accept();
		return true;
	}
	return QObject::eventFilter(object, event);
}

void PositionTracker::watchAncestors() {
	unwatchAncestors();
	auto ancestor = _input->parentWidget();
	while (ancestor && !ancestor->isWindow()) {
		ancestor->installEventFilter(this);
		_ancestors.push_back(ancestor);
		ancestor = ancestor->parentWidget();
	}
}

void PositionTracker::unwatchAncestors() {
	for (const auto &ancestor : base::take(_ancestors)) {
		if (ancestor) {
			ancestor->removeEventFilter(this);
		}
	}
}

void PositionTracker::refresh() {
	if (QGuiApplication::focusObject() != _input.get()) {
		return;
	}
	const auto position = _input->mapTo(_input->window(), QPoint());
	const auto method = QGuiApplication::inputMethod();
	method->setInputItemTransform(
		QTransform::fromTranslate(position.x(), position.y()));
	method->setInputItemRectangle(_input->rect());
}

TouchFilter::TouchFilter(not_null<QTextEdit*> edit)
: QObject(edit)
, _edit(edit) {
	edit->viewport()->installEventFilter(this);
}

bool TouchFilter::eventFilter(QObject *object, QEvent *event) {
	if (!_replaying) {
		switch (event->type()) {
		case QEvent::MouseButtonPress:
			if (pressed(static_cast<QMouseEvent*>(event))) {
				return true;
			}
			break;
		case QEvent::MouseMove:
			if (moved(static_cast<QMouseEvent*>(event))) {
				return true;
			}
			break;
		case QEvent::MouseButtonRelease:
			if (released(static_cast<QMouseEvent*>(event))) {
				return true;
			}
			break;
		default: break;
		}
	}
	return QObject::eventFilter(object, event);
}

bool TouchFilter::pressed(not_null<QMouseEvent*> e) {
	_press = nullptr;
	LastPressed = crl::now();
	_dragging = false;
	if (e->source() == Qt::MouseEventNotSynthesized
		|| e->button() != Qt::LeftButton) {
		return false;
	}
	_press.reset(e->clone());
	_scrollFrom = _edit->verticalScrollBar()->value();
	return true;
}

bool TouchFilter::moved(not_null<QMouseEvent*> e) {
	if (!_press) {
		return false;
	} else if (!(e->buttons() & Qt::LeftButton)) {
		_press = nullptr;
		return false;
	}
	const auto delta = (e->globalPosition()
		- _press->globalPosition()).toPoint();
	if (!_dragging) {
		const auto distance = QApplication::startDragDistance();
		_dragging = (delta.manhattanLength() >= distance);
	}
	if (_dragging) {
		_edit->verticalScrollBar()->setValue(_scrollFrom - delta.y());
	}
	return true;
}

bool TouchFilter::released(not_null<QMouseEvent*> e) {
	const auto press = base::take(_press);
	const auto near = QApplication::startDragDistance();
	if (!press) {
		return false;
	} else if (_dragging
		|| !_edit->viewport()->rect().marginsAdded(
			{ near, near, near, near }).contains(e->pos())) {
		return true;
	}
	const auto weak = QPointer<QObject>(this);
	_replaying = true;
	QCoreApplication::sendEvent(_edit->viewport(), press.get());
	if (!weak) {
		return true;
	}
	_replaying = false;
	return false;
}

} // namespace

void TrackTextInputPosition(not_null<QWidget*> input) {
	new PositionTracker(input);
}

void SetupTextEditTouch(not_null<QTextEdit*> edit) {
	new TouchFilter(edit);
}

} // namespace Ui::Platform

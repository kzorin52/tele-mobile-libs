// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "webview/webview_dialog_mobile.h"

#include <rpl/rpl.h>
#include <range/v3/all.hpp>
#include <crl/crl.h>
#include <crl/crl_on_main.h>

#include "base/basic_types.h"
#include "base/variant.h"
#include "base/weak_ptr.h"
#include "base/weak_qptr.h"
#include "ui/integration.h"
#include "ui/layers/generic_box.h"
#include "ui/layers/layer_manager.h"
#include "ui/qt_object_factory.h"
#include "ui/rp_widget.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "styles/style_layers.h"
#include "styles/style_widgets.h"

#include <QtCore/QPointer>
#include <QtGui/QGuiApplication>
#include <QtGui/QScreen>

namespace Webview {
namespace {

class PopupHost final : public Ui::RpWidget {
public:
	explicit PopupHost(Fn<void()> closed);

	[[nodiscard]] Ui::LayerManager &layers() {
		return _layers;
	}

private:
	void focusInEvent(QFocusEvent *e) override;

	Ui::LayerManager _layers;

};

PopupHost::PopupHost(Fn<void()> closed)
: RpWidget(nullptr)
, _layers(this) {
	setWindowFlags(Qt::Window
		| Qt::FramelessWindowHint
		| Qt::NoDropShadowWindowHint
		| Qt::ExpandedClientAreaHint);
	setAttribute(Qt::WA_NoSystemBackground);
	setAttribute(Qt::WA_TranslucentBackground);
	setGeometry(QGuiApplication::primaryScreen()->geometry());
	_layers.setHideByBackgroundClick(true);
	_layers.layerShownValue(
	) | rpl::skip(1) | rpl::filter(
		!rpl::mappers::_1
	) | rpl::on_next(closed, lifetime());
}

void PopupHost::focusInEvent(QFocusEvent *e) {
	_layers.setFocus();
}

void FillPopupBox(
		not_null<Ui::GenericBox*> box,
		const PopupArgs &args,
		not_null<PopupResult*> result) {
	if (!args.title.isEmpty()) {
		box->setTitle(rpl::single(args.title));
	}
	box->addRow(
		object_ptr<Ui::FlatLabel>(box, rpl::single(args.text), st::boxLabel),
		(args.title.isEmpty() ? st::boxPadding : st::boxRowPadding));
	const auto input = args.value
		? box->addRow(object_ptr<Ui::InputField>(
			box,
			st::defaultInputField,
			rpl::single(QString()),
			*args.value))
		: nullptr;
	const auto finish = [=](std::optional<QString> id) {
		if (id) {
			result->id = id;
		}
		if (input) {
			result->value = input->getLastText();
		}
		box->closeBox();
	};
	if (input) {
		box->setFocusCallback([=] {
			input->setFocusFast();
		});
		input->submits() | rpl::on_next([=] {
			finish(std::nullopt);
		}, input->lifetime());
	}
	const auto integration = &Ui::Integration::Instance();
	for (const auto &descriptor : args.buttons) {
		using Type = PopupArgs::Button::Type;
		const auto text = [&] {
			switch (descriptor.type) {
			case Type::Default: return descriptor.text;
			case Type::Ok: return integration->phraseButtonOk();
			case Type::Close: return integration->phraseButtonClose();
			case Type::Cancel: return integration->phraseButtonCancel();
			case Type::Destructive: return descriptor.text;
			}
			Unexpected("Button type in webview popup.");
		}();
		box->addButton(
			rpl::single(text),
			[=, id = descriptor.id] { finish(id); },
			((descriptor.type == Type::Destructive)
				? st::attentionBoxButton
				: st::defaultBoxButton));
	}
}

} // namespace

MobilePopup ShowMobilePopup(
		const PopupArgs &args,
		not_null<PopupResult*> result,
		Fn<void()> closed) {
	auto host = base::make_unique_q<PopupHost>(std::move(closed));
	const auto raw = host.get();
	raw->showMaximized();
	raw->activateWindow();
	raw->layers().showBox(
		Box([&](not_null<Ui::GenericBox*> box) {
			FillPopupBox(box, args, result);
		}));
	return {
		.widget = std::move(host),
		.hide = crl::guard(raw, [=] {
			raw->layers().hideAll();
		}),
	};
}

} // namespace Webview

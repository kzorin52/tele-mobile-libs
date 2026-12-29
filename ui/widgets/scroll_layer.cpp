// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/widgets/scroll_layer.h"

#include "ui/rhi/rhi_layer.h"
#include "ui/widgets/elastic_scroll.h"
#include "ui/qt_object_factory.h"
#include "ui/ui_utility.h"
#include "base/event_filter.h"
#include "base/invoke_queued.h"
#include "styles/style_basic.h"

#include <QtGui/QBackingStore>
#include <QtGui/QPainter>
#include <QtGui/QtEvents>

#include <cmath>

namespace Ui {
namespace {

constexpr auto kUnderTexture = 0;
constexpr auto kContentTexture = 1;
constexpr auto kSpriteTextures = 2;
constexpr auto kPartRows = 256;
constexpr auto kFrameBudget = crl::profile_time(2000);
constexpr auto kScrollingTimeout = crl::time(100);
constexpr auto kPrepareStep = 64;
constexpr auto kAheadRows = 192;
constexpr auto kAheadStep = 96;
constexpr auto kRemainderRows = 1;
constexpr auto kIdleDelay = crl::time(200);
constexpr auto kIdleRows = 128;

struct SharedUnder {
	ScrollLayerUnderKey key = {};
	int ratio = 0;
	std::shared_ptr<Rhi::Snapshot> picture;
};

bool PaintingNow = false;
bool PreparingNow = false;
std::vector<not_null<ScrollLayer*>> Layers;

[[nodiscard]] SharedUnder &LastUnder() {
	static auto result = SharedUnder();
	return result;
}

[[nodiscard]] int Wrap(int value, int limit) {
	const auto result = value % limit;
	return (result < 0) ? (result + limit) : result;
}

} // namespace

ScrollLayer::ScrollLayer(ScrollLayerArgs &&args)
: _args(std::move(args))
, _idleTimer([=] { updateAllLater(); }) {
	base::install_event_filter(&_context, _args.content, [=](
			not_null<QEvent*> e) {
		if (e->type() == QEvent::Paint && !_active) {
			refresh();
		}
		return base::EventFilterResult::Continue;
	});
	InvokeQueued(_args.content, crl::guard(&_context, [=] { refresh(); }));
	_args.scroll->lifetime().add(crl::guard(&_context, [=] {
		_scrollAlive = false;
	}));
	Layers.push_back(this);
}

ScrollLayer::~ScrollLayer() {
	Layers.erase(ranges::remove(Layers, not_null(this)), end(Layers));
	if (_scrollAlive) {
		_args.scroll->setContentLayered(false);
	}
	delete _layer;
}

bool ScrollLayer::covers(QPaintDevice *device) const {
	return _active && storeIs(device);
}

bool ScrollLayer::storeIs(QPaintDevice *device) const {
	const auto store = _args.content->window()->backingStore();
	return store && (store->paintDevice() == device);
}

bool ScrollLayer::Painting() {
	return PaintingNow;
}

void ScrollLayer::ReleaseMemory() {
	LastUnder() = SharedUnder();
	Rhi::Layer::ReleaseMemory();
}

void ScrollLayer::InvalidateAll() {
	LastUnder() = SharedUnder();
	for (const auto &layer : Layers) {
		layer->invalidate();
	}
}

bool ScrollLayer::Starting() {
	return ranges::any_of(Layers, [](not_null<ScrollLayer*> layer) {
		return layer->_args.content->isVisible()
			&& (layer->_switching
				|| (layer->_active && layer->_size.isEmpty()));
	});
}

bool ScrollLayer::Preparing() {
	return PreparingNow;
}

bool ScrollLayer::scrolling() const {
	return _active && (crl::now() - _movedAt < kScrollingTimeout);
}

void ScrollLayer::updateLater(QRect rect) {
	if (!_active) {
		_args.content->update(rect);
		return;
	}
	for (const auto &already : _late) {
		if (already.contains(rect)) {
			return;
		}
	}
	_late.push_back(rect);
	_layer->update();
}

void ScrollLayer::updateWhenIdle() {
	if (_active) {
		_idleTimer.callOnce(kIdleDelay);
	}
}

void ScrollLayer::updateAllLater() {
	if (!_active || _size.isEmpty()) {
		return;
	} else if (scrolling()) {
		_idleTimer.callOnce(kIdleDelay);
		return;
	}
	const auto top = -_args.content->y();
	const auto till = _size.height() + kRemainderRows;
	for (auto y = -kRemainderRows; y < till; y += kIdleRows) {
		_late.push_back({ 0, top + y, _size.width(), kIdleRows });
	}
	for (auto &sprite : _sprites) {
		sprite.valid = false;
	}
	_layer->update();
}

void ScrollLayer::dropContent() {
	_valid = QRegion();
	_late.clear();
	for (auto &sprite : _sprites) {
		sprite.valid = false;
	}
}

bool ScrollLayer::rendering() const {
	return _rendering;
}

void ScrollLayer::refresh() {
	const auto active = Rhi::Layer::Available()
		&& (!_args.allowed || _args.allowed());
	if (_active != active && !_switching) {
		_switching = true;
		InvokeQueued(_args.content, [=] {
			_switching = false;
			setActive(active);
		});
	}
}

void ScrollLayer::invalidate() {
	LastUnder() = SharedUnder();
	dropContent();
	_underValid = false;
	if (_layer) {
		_layer->update();
	}
}

void ScrollLayer::setActive(bool active) {
	if (_active == active) {
		return;
	}
	_active = active;
	_args.scroll->setContentLayered(active, active
		? crl::guard(&_context, [=] { moved(); })
		: Fn<void()>());
	if (!active) {
		delete _layer;
		clear();
		_args.content->update();
		return;
	}
	const auto scroll = _args.scroll;
	_layer = CreateChild<Rhi::Layer>(scroll.get(), [=] { render(); });
	scroll->sizeValue(
	) | rpl::on_next([=](QSize size) {
		_layer->setGeometry(QRect(QPoint(), size));
	}, _layer->lifetime());
	_layer->events(
	) | rpl::filter([](not_null<QEvent*> e) {
		return (e->type() == QEvent::Hide);
	}) | rpl::on_next([=] {
		if (_scrollAlive) {
			_args.scroll->showRemainder(0.);
		}
		clear();
	}, _layer->lifetime());
	base::install_event_filter(_layer, _args.content, [=](
			not_null<QEvent*> e) {
		if (e->type() == QEvent::Move) {
			const auto y = _args.content->y();
			_movingDown = (y < _movedTo);
			_movedTo = y;
			moved();
		}
		return base::EventFilterResult::Continue;
	});
	style::PaletteChanged(
	) | rpl::on_next([=] {
		invalidate();
	}, _layer->lifetime());
	_layer->lower();
	_args.content->lower();
	_layer->showContentOf(_args.content, [=](const QRegion &region) {
		contentDirty(region);
	});
	_layer->setWholeRepaint([=] { _parentRepainted = true; });
	_layer->show();
}

void ScrollLayer::moved() {
	_movedAt = crl::now();
	_layer->update();
	updateWhenIdle();
}

void ScrollLayer::contentDirty(const QRegion &region) {
	_valid -= region;
	for (auto &sprite : _sprites) {
		if (region.intersects(sprite.rect)) {
			sprite.valid = false;
		}
	}
}

void ScrollLayer::clear() {
	_valid = QRegion();
	_underValid = false;
	_size = QSize();
	_placed.clear();
	_late.clear();
	_buffer = QImage();
	if (_layer) {
		for (auto i = 0, count = int(_sprites.size()); i != count; ++i) {
			_layer->resetTexture(kSpriteTextures + i, QSize());
		}
	}
	_sprites.clear();
	if (_layer) {
		_layer->setQuads({});
		_layer->resetTexture(kUnderTexture, QSize());
		_layer->resetTexture(kContentTexture, QSize());
	}
}

void ScrollLayer::render() {
	refresh();

	const auto size = _layer->size();
	const auto ratio = style::DevicePixelRatio();
	const auto generation = _layer->generation();
	if (size.isEmpty()) {
		return;
	} else if (_size != size
		|| _ratio != ratio
		|| _generation != generation) {
		_size = size;
		_ratio = ratio;
		_generation = generation;
		dropContent();
		_underValid = false;
		_buffer = QImage();
		_layer->resetTexture(
			kContentTexture,
			QSize(size.width(), ringHeight()) * ratio);
	}
	showRestoredRemainder();
	if (_args.paintUnder) {
		renderUnder();
	}
	renderContent();
}

void ScrollLayer::renderUnder() {
	const auto changed = _args.underChanged();
	if (_underValid && !changed) {
		shareUnder();
		return;
	}
	_underShared = takeSharedUnder();
	if (_underShared) {
		_underValid = true;
		return;
	}
	_layer->resetTexture(kUnderTexture, _size * _ratio);
	auto image = QImage(
		_size * _ratio,
		QImage::Format_ARGB32_Premultiplied);
	image.setDevicePixelRatio(_ratio);
	{
		auto p = QPainter(&image);
		_args.paintUnder(p, QRect(QPoint(), _size));
	}
	image.setDevicePixelRatio(1.);
	_layer->upload(kUnderTexture, QPoint(), std::move(image));
	_underValid = true;
}

bool ScrollLayer::takeSharedUnder() {
	const auto &last = LastUnder();
	const auto key = (last.picture && _args.underShared)
		? _args.underShared()
		: std::nullopt;
	if (!key
		|| *key != last.key
		|| last.ratio != _ratio
		|| last.picture->lost()
		|| last.picture->size() != _size * _ratio) {
		return false;
	}
	_layer->showSnapshot(kUnderTexture, last.picture);
	return true;
}

void ScrollLayer::shareUnder() {
	if (_underShared || !_args.underShared) {
		return;
	}
	const auto key = _args.underShared();
	auto picture = key ? _layer->shareTexture(kUnderTexture) : nullptr;
	if (picture) {
		_underShared = true;
		LastUnder() = {
			.key = *key,
			.ratio = _ratio,
			.picture = std::move(picture),
		};
	}
}

void ScrollLayer::renderContent() {
	const auto started = crl::profile();
	const auto content = _args.content;
	const auto position = content->pos();
	const auto visible = QRect(-position, _size).marginsAdded(
		{ 0, kRemainderRows, 0, kRemainderRows }
	).intersected(content->rect());

	if (_args.floating) {
		renderFloating();
	}

	const auto ring = ringRect(visible);
	_valid &= ring;
	auto missing = QRegion(visible) - _valid;
	if (_args.paintsAhead && scrolling() && !missing.isEmpty()) {
		const auto &next = _movingDown
			? *(missing.end() - 1)
			: *missing.begin();
		const auto leading = _movingDown
			? (next.y() + next.height() == visible.y() + visible.height())
			: (next.y() == visible.y());
		if (leading && next.height() < kAheadStep) {
			const auto top = _movingDown
				? next.y()
				: (next.y() + next.height() - kAheadStep);
			missing += QRegion(ring.intersected(
				QRect(visible.x(), top, visible.width(), kAheadStep))) - _valid;
		}
	}
	if (base::take(_parentRepainted)
		&& missing.boundingRect() != visible) {
		updateWhenIdle();
	}
	_valid += missing;

	const auto wasCovered = base::take(_covered);
	_covered = _args.covered && _args.covered();
	if (_covered) {
		for (const auto &rect : missing) {
			for (auto y = 0; y < rect.height(); y += kIdleRows) {
				_late.push_back(rect.intersected(QRect(
					rect.x(),
					rect.y() + y,
					rect.width(),
					kIdleRows)));
			}
		}
	}

	auto part = QRect();
	const auto flush = [&] {
		for (auto y = part.y(); y < part.y() + part.height(); y += kPartRows) {
			renderPart(part.intersected(
				QRect(part.x(), y, part.width(), kPartRows)));
		}
	};
	for (const auto &rect : _covered ? QRegion() : missing) {
		if (rect.y() > part.y() + part.height()) {
			flush();
			part = rect;
		} else {
			part = part.united(rect);
		}
	}
	flush();
	renderLate((wasCovered && !_covered)
		? std::numeric_limits<crl::profile_time>::max()
		: (started + kFrameBudget));
	if (scrolling()
		&& crl::profile() - started < kFrameBudget
		&& (!missing.isEmpty() || !renderAhead(visible))) {
		prepareAhead(visible);
	}

	auto quads = std::vector<Rhi::LayerQuad>();
	const auto pixels = QSizeF(_size * _ratio);
	if (_args.paintUnder) {
		quads.push_back({
			.texture = kUnderTexture,
			.to = QRectF(QPointF(), pixels),
			.from = QRectF(QPointF(), pixels),
			.blend = false,
		});
	} else {
		quads.push_back({
			.to = QRectF(QPointF(), pixels),
			.from = QRectF(0., 0., 1., 1.),
			.color = _args.scroll->overscrollBg(),
			.blend = false,
		});
	}
	const auto shift = QPoint(0, -remainderPixels());
	if (!visible.isEmpty()) {
		const auto to = QRect(
			visible.topLeft() + position,
			visible.size());
		quads.push_back({
			.texture = kContentTexture,
			.to = QRectF(
				QPointF(to.topLeft() * _ratio + shift),
				to.size() * _ratio),
			.from = QRectF(
				visible.x() * _ratio,
				Wrap(visible.y() * _ratio, ringHeight() * _ratio),
				visible.width() * _ratio,
				visible.height() * _ratio),
			.blend = (_args.paintUnder != nullptr),
		});
	}
	for (auto i = 0, count = int(_sprites.size()); i != count; ++i) {
		const auto &sprite = _sprites[i];
		if (sprite.key) {
			const auto to = sprite.rect.translated(position);
			const auto size = to.size() * _ratio;
			quads.push_back({
				.texture = kSpriteTextures + i,
				.to = QRectF(
					QPointF(to.topLeft() * _ratio
						+ (sprite.stuck ? QPoint() : shift)),
					size),
				.from = QRectF(QPointF(), size),
			});
		}
	}
	_layer->setQuads(std::move(quads));
}

int ScrollLayer::ringHeight() const {
	return _size.height()
		+ (_args.paintsAhead ? kAheadRows : (2 * kRemainderRows));
}

void ScrollLayer::showRemainder(float64 remainder) {
	if (_active && _scrollAlive && !_args.scroll->touchMoving()) {
		_args.scroll->showRemainder(remainder);
	}
}

void ScrollLayer::restoreRemainder(float64 remainder) {
	_restoredRemainder = remainder;
}

void ScrollLayer::showRestoredRemainder() {
	const auto y = _args.content->y();
	const auto height = _args.content->height();
	if (!_restoredRemainder || height <= _size.height()) {
		return;
	}
	const auto remainder = base::take(_restoredRemainder);
	if (y < 0 && y + height > _size.height()) {
		_args.scroll->showRemainder(remainder);
	}
}

float64 ScrollLayer::remainder() const {
	return _args.scroll->remainder();
}

int ScrollLayer::remainderPixels() const {
	return int(std::floor(_args.scroll->remainder() * _ratio + 0.5));
}

QRect ScrollLayer::ringRect(QRect visible) const {
	if (visible.isEmpty()) {
		return QRect();
	}
	const auto height = ringHeight();
	const auto top = _movingDown
		? visible.y()
		: (visible.y() + visible.height() - height);
	return QRect(visible.x(), top, visible.width(), height).intersected(
		_args.content->rect());
}

bool ScrollLayer::renderAhead(QRect visible) {
	const auto ahead = QRegion(ringRect(visible)) - _valid;
	if (ahead.isEmpty()) {
		return false;
	}
	const auto &next = _movingDown ? *ahead.begin() : *(ahead.end() - 1);
	const auto height = std::min(next.height(), kAheadStep);
	const auto part = QRect(
		next.x(),
		_movingDown ? next.y() : (next.y() + next.height() - height),
		next.width(),
		height);
	renderPart(part);
	_valid += part;
	return true;
}

void ScrollLayer::renderLate(crl::profile_time till) {
	const auto visible = _valid.boundingRect();
	while (!_late.empty() && crl::profile() < till) {
		const auto rect = _late.front().intersected(visible);
		_late.erase(begin(_late));
		if (!rect.isEmpty()) {
			for (auto y = rect.y(); y < rect.y() + rect.height();) {
				const auto part = rect.intersected(
					QRect(rect.x(), y, rect.width(), kPartRows));
				renderPart(part);
				y += part.height();
			}
		}
	}
	if (!_late.empty()) {
		_layer->update();
	}
}

void ScrollLayer::prepareAhead(QRect visible) {
	const auto edge = _movingDown
		? (visible.y() + visible.height())
		: visible.y();
	const auto limit = edge + (_movingDown ? 1 : -1) * visible.height();
	const auto ahead = _movingDown
		? (_preparedTill >= edge && _preparedTill <= limit)
		: (_preparedTill <= edge && _preparedTill >= limit);
	const auto y = ahead ? _preparedTill : edge;
	const auto height = _args.content->height();
	if (y == limit || y < 0 || y >= height) {
		return;
	}
	PreparingNow = true;
	if (_args.prepareAhead) {
		_preparedTill = _args.prepareAhead(y, _movingDown).value_or(limit);
	} else {
		auto image = QImage(
			QSize(_ratio, _ratio),
			QImage::Format_ARGB32_Premultiplied);
		image.setDevicePixelRatio(_ratio);
		_rendering = PaintingNow = true;
		Rhi::Layer::PaintContent(_args.content, image, QRect(0, y, 1, 1));
		_rendering = PaintingNow = false;
		_preparedTill = y + (_movingDown ? kPrepareStep : -kPrepareStep);
	}
	PreparingNow = false;
}

void ScrollLayer::renderFloating() {
	const auto floating = _args.floating();
	auto placed = std::vector<QRect>();
	for (const auto &entry : floating) {
		if (!entry.moves) {
			placed.push_back(entry.rect);
		}
	}
	for (const auto &rect : _placed) {
		if (!ranges::contains(placed, rect)) {
			_valid -= rect;
		}
	}
	for (const auto &rect : placed) {
		if (!ranges::contains(_placed, rect)) {
			_valid -= rect;
		}
	}
	_placed = std::move(placed);

	for (auto &sprite : _sprites) {
		if (sprite.key && !ranges::any_of(floating, [&](const auto &entry) {
			return entry.moves && (entry.key == sprite.key);
		})) {
			sprite = Sprite();
		}
	}
	for (const auto &entry : floating) {
		if (!entry.moves) {
			continue;
		}
		auto i = ranges::find(_sprites, entry.key, &Sprite::key);
		if (i == end(_sprites)) {
			i = ranges::find(_sprites, uint64(0), &Sprite::key);
			if (i == end(_sprites)) {
				i = _sprites.insert(end(_sprites), Sprite());
			}
			i->key = entry.key;
		}
		if (i->rect.size() != entry.rect.size()
			|| i->state != entry.state) {
			i->valid = false;
		}
		i->state = entry.state;
		i->stuck = entry.stuck;
		i->rect = entry.rect;
		if (i->valid) {
			continue;
		}
		i->valid = true;
		auto image = QImage(
			entry.rect.size() * _ratio,
			QImage::Format_ARGB32_Premultiplied);
		image.setDevicePixelRatio(_ratio);
		image.fill(Qt::transparent);
		{
			auto p = QPainter(&image);
			p.translate(-entry.rect.topLeft());
			_args.paintFloating(p, entry.rect);
		}
		image.setDevicePixelRatio(1.);
		const auto index = kSpriteTextures + int(i - begin(_sprites));
		_layer->resetTexture(index, image.size());
		_layer->upload(index, QPoint(), std::move(image));
	}
}

QImage ScrollLayer::acquireImage(QSize size) {
	constexpr auto kFormat = QImage::Format_ARGB32_Premultiplied;
	const auto bytes = qsizetype(4) * size.width() * size.height();
	if (_buffer.isNull() || _buffer.sizeInBytes() < bytes) {
		_buffer = QImage(
			_size.width() * _ratio,
			kPartRows * _ratio,
			kFormat);
	} else if (!_buffer.isDetached()) {
		return QImage(size, kFormat);
	}
	const auto bits = _buffer.bits();
	return QImage(
		bits,
		size.width(),
		size.height(),
		size.width() * 4,
		kFormat,
		[](void *image) { delete static_cast<QImage*>(image); },
		new QImage(_buffer));
}

void ScrollLayer::renderPart(QRect part) {
	const auto size = part.size() * _ratio;
	auto image = acquireImage(size);
	image.setDevicePixelRatio(_ratio);
	image.fill(Qt::transparent);
	_rendering = PaintingNow = true;
	Rhi::Layer::PaintContent(_args.content, image, part);
	_rendering = PaintingNow = false;
	image.setDevicePixelRatio(1.);

	const auto left = part.x() * _ratio;
	const auto limit = ringHeight() * _ratio;
	const auto from = Wrap(part.y() * _ratio, limit);
	const auto first = std::min(size.height(), limit - from);
	if (first == size.height()) {
		_layer->upload(kContentTexture, QPoint(left, from), std::move(image));
		return;
	}
	_layer->upload(
		kContentTexture,
		QPoint(left, from),
		image.copy(0, 0, size.width(), first));
	_layer->upload(
		kContentTexture,
		QPoint(left, 0),
		image.copy(0, first, size.width(), size.height() - first));
}

} // namespace Ui

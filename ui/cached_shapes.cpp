// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/cached_shapes.h"

#include "ui/painter.h"

#include <QtCore/QThread>

namespace Ui {
namespace {

constexpr auto kMaxShapes = 32;
constexpr auto kMaxShapeBytes = 256 * 1024;
constexpr auto kMaxBytes = 512 * 1024;

struct ShapeKey {
	QSize size;
	float64 radius = 0.;
	QRgb color = 0;
	int ratio = 0;

	friend inline bool operator==(
		const ShapeKey &,
		const ShapeKey &) = default;
};

struct Shape {
	ShapeKey key;
	QImage image;
};

[[nodiscard]] std::vector<Shape> &Shapes() {
	static auto Result = std::vector<Shape>();
	return Result;
}

[[nodiscard]] int CacheableRatio(const QPainter &p) {
	const auto &transform = p.deviceTransform();
	const auto ratio = int(transform.m11());
	const auto whole = [](float64 value) {
		return value == std::floor(value);
	};
	return (transform.type() <= QTransform::TxScale
		&& ratio > 0
		&& transform.m11() == ratio
		&& transform.m22() == ratio
		&& whole(transform.dx())
		&& whole(transform.dy())
		&& p.opacity() == 1.
		&& p.compositionMode() == QPainter::CompositionMode_SourceOver
		&& p.device()->devicePixelRatio() == ratio
		&& QThread::isMainThread())
		? ratio
		: 0;
}

template <typename Paint>
[[nodiscard]] const QImage &Lookup(const ShapeKey &key, Paint &&paint) {
	auto &shapes = Shapes();
	const auto i = ranges::find(shapes, key, &Shape::key);
	if (i != end(shapes)) {
		std::rotate(begin(shapes), i, i + 1);
		return shapes.front().image;
	}
	auto image = QImage(
		key.size * key.ratio,
		QImage::Format_ARGB32_Premultiplied);
	image.setDevicePixelRatio(key.ratio);
	image.fill(Qt::transparent);
	{
		auto p = QPainter(&image);
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(QColor::fromRgba(key.color));
		paint(p);
	}
	shapes.insert(begin(shapes), Shape{ key, std::move(image) });
	auto bytes = 0;
	const auto till = ranges::find_if(shapes, [&](const Shape &shape) {
		bytes += shape.image.sizeInBytes();
		return (bytes > kMaxBytes);
	});
	shapes.erase(till, end(shapes));
	if (shapes.size() > kMaxShapes) {
		shapes.resize(kMaxShapes);
	}
	return shapes.front().image;
}

void DrawPart(
		QPainter &p,
		QPoint position,
		const QImage &image,
		QRect part,
		int ratio) {
	if (ratio <= 2) {
		p.drawImage(QRect(position, part.size() / ratio), image, part);
		return;
	}
	const auto was = p.worldTransform();
	p.scale(1. / ratio, 1. / ratio);
	p.drawImage(QRect(position * ratio, part.size()), image, part);
	p.setWorldTransform(was);
}

} // namespace

void PaintCachedEllipse(QPainter &p, QRect rect, const QColor &color) {
	const auto ratio = CacheableRatio(p);
	const auto bytes = rect.width() * rect.height() * ratio * ratio * 4;
	if (!ratio || rect.isEmpty() || bytes > kMaxShapeBytes) {
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(color);
		p.drawEllipse(rect);
		return;
	}
	const auto &image = Lookup({
		.size = rect.size(),
		.color = color.rgba(),
		.ratio = ratio,
	}, [&](QPainter &q) {
		q.drawEllipse(QRect(QPoint(), rect.size()));
	});
	DrawPart(p, rect.topLeft(), image, image.rect(), ratio);
}

void PaintCachedVerticalBar(
		QPainter &p,
		QRect rect,
		float64 radius,
		const QColor &color) {
	const auto cap = int(std::ceil(radius));
	const auto ratio = CacheableRatio(p);
	if (!ratio
		|| rect.height() <= 4 * cap
		|| rect.width() < 2 * radius) {
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(color);
		p.drawRoundedRect(rect, radius, radius);
		return;
	}
	const auto caps = QSize(rect.width(), 4 * cap);
	const auto &image = Lookup({
		.size = caps,
		.radius = radius,
		.color = color.rgba(),
		.ratio = ratio,
	}, [&](QPainter &q) {
		q.drawRoundedRect(QRect(QPoint(), caps), radius, radius);
	});
	const auto part = QSize(rect.width(), cap) * ratio;
	DrawPart(p, rect.topLeft(), image, QRect(QPoint(), part), ratio);
	p.fillRect(rect.marginsRemoved({ 0, cap, 0, cap }), color);
	DrawPart(
		p,
		rect.topLeft() + QPoint(0, rect.height() - cap),
		image,
		QRect(QPoint(0, 3 * cap * ratio), part),
		ratio);
}

void ClearCachedShapes() {
	Shapes().clear();
}

} // namespace Ui

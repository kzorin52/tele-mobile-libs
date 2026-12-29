// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/rhi/rhi_layer.h"

#include "ui/gl/gl_detection.h"
#include "ui/rhi/rhi_shader.h"

#include <QtGui/QBackingStore>
#include <QtGui/QPainter>
#include <QtGui/QPaintEngine>
#include <crl/crl_on_main.h>

#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0) && !defined DESKTOP_APP_DISABLE_PRIVATE_QT_API
#include <qpa/qplatformbackingstore.h>
#endif // Qt >= 6.7 && !DESKTOP_APP_DISABLE_PRIVATE_QT_API

#ifdef QT_COMPOSITED_LAYERS
#include <rhi/qrhi.h>

QT_BEGIN_NAMESPACE
Q_WIDGETS_EXPORT void qt_widget_set_composited_layer(
	QWidget *widget,
	QPlatformCompositedLayer *layer);
Q_WIDGETS_EXPORT void qt_widget_set_content_shown_by(
	QWidget *content,
	QWidget *layer);
Q_WIDGETS_EXPORT void qt_widget_paint_content(
	QWidget *content,
	QImage *image,
	const QRect &rect);
QT_END_NAMESPACE
#endif // QT_COMPOSITED_LAYERS

namespace Ui::Rhi {

#ifdef QT_COMPOSITED_LAYERS

namespace {

struct Vertex {
	float position[2];
	float texture[2];
	float color[4];
};

constexpr auto kVerticesInQuad = 6;

void DrawQuad(
		not_null<QRhiCommandBuffer*> cb,
		not_null<QRhiGraphicsPipeline*> pipeline,
		not_null<QRhiShaderResourceBindings*> bindings,
		not_null<QRhiBuffer*> vertices,
		quint32 offset,
		QSize target) {
	cb->setGraphicsPipeline(pipeline);
	cb->setViewport({
		0,
		0,
		float(target.width()),
		float(target.height()),
	});
	cb->setShaderResources(bindings);
	const auto input = QRhiCommandBuffer::VertexInput(vertices, offset);
	cb->setVertexInput(0, 1, &input);
	cb->draw(kVerticesInQuad);
}

} // namespace

class Snapshot::Private final {
public:
	enum class Origin {
		Rendered,
		Uploaded,
	};

	Private(
		QRhi *rhi,
		std::shared_ptr<QRhiTexture> texture,
		Origin origin)
	: _rhi(rhi)
	, _texture(std::move(texture))
	, _size(_texture->pixelSize())
	, _origin(origin) {
		_rhi->addCleanupCallback(this, [=](QRhi*) {
			_texture = nullptr;
			_rhi = nullptr;
		});
	}
	~Private() {
		if (_rhi) {
			_rhi->removeCleanupCallback(this);
		}
	}

	[[nodiscard]] QRhiTexture *texture(QRhi *rhi) const {
		return (_rhi == rhi) ? _texture.get() : nullptr;
	}
	[[nodiscard]] QSize size() const {
		return _size;
	}
	[[nodiscard]] bool lost() const {
		return !_texture;
	}
	[[nodiscard]] bool rendered() const {
		return (_origin == Origin::Rendered);
	}

private:
	QRhi *_rhi = nullptr;
	std::shared_ptr<QRhiTexture> _texture;
	const QSize _size;
	const Origin _origin;

};

class Layer::Private final : public QPlatformCompositedLayer {
public:
	explicit Private(not_null<Layer*> widget);
	~Private();

	static void ReleaseMemory();

	void resetTexture(int index, QSize size);
	void upload(int index, QPoint to, QImage image);
	void showSnapshot(int index, std::shared_ptr<Snapshot> snapshot);
	[[nodiscard]] std::shared_ptr<Snapshot> shareTexture(int index);

	Fn<void(QPainter&)> holes;
	Fn<void(const QRegion&)> dirty;
	Fn<void()> whole;
	std::vector<LayerQuad> quads;
	int generation = 0;

private:
	struct Texture {
		QSize size;
		std::shared_ptr<Snapshot> snapshot;
		std::shared_ptr<QRhiTexture> texture;
		std::shared_ptr<QRhiShaderResourceBindings> bindings;
		std::vector<std::pair<QPoint, QImage>> uploads;
	};
	struct Draw {
		int texture = 0;
		bool blend = false;
	};
	struct Shared {
		QRhi *rhi = nullptr;
		QVector<quint32> format;
		std::shared_ptr<QRhiSampler> sampler;
		std::shared_ptr<QRhiGraphicsPipeline> opaque;
		std::shared_ptr<QRhiGraphicsPipeline> blended;
		Texture white;
	};
	class LastFrame;

	[[nodiscard]] static std::vector<std::shared_ptr<Shared>> &AllShared();
	[[nodiscard]] static std::shared_ptr<Shared> CreateShared(
		QRhi *rhi,
		QRhiRenderPassDescriptor *renderPass,
		QRhiResourceUpdateBatch *updates);
	[[nodiscard]] static std::shared_ptr<QRhiGraphicsPipeline> CreatePipeline(
		QRhi *rhi,
		QRhiRenderPassDescriptor *renderPass,
		QRhiShaderResourceBindings *bindings,
		bool blend);
	[[nodiscard]] static bool EnsureTexture(
		Texture &entry,
		QRhi *rhi,
		QRhiSampler *sampler);
	[[nodiscard]] static bool CreateBindings(
		Texture &entry,
		QRhiTexture *texture,
		QRhi *rhi,
		QRhiSampler *sampler);
	static void ApplyUploads(
		Texture &entry,
		QRhiResourceUpdateBatch *updates);

	void prepare(
		QRhi *rhi,
		QRhiRenderPassDescriptor *renderPass,
		QRhiResourceUpdateBatch *updates,
		const QSize &target,
		const QRect &geometry,
		const QRect &clip) override;
	void draw(QRhiCommandBuffer *cb) override;
	void punch(QPainter *painter, const QRect &rect) override;
	void contentDirty(const QRegion &region) override;
#ifdef QT_COMPOSITION_COPY
	std::shared_ptr<QPlatformCompositedLayer> lastFrame() const override;
#endif // QT_COMPOSITION_COPY

	void release();
	[[nodiscard]] bool ensureCreated(
		QRhi *rhi,
		QRhiRenderPassDescriptor *renderPass,
		QRhiResourceUpdateBatch *updates);
	[[nodiscard]] bool ensureTexture(Texture &entry);

	const not_null<Layer*> _widget;
	QRhi *_rhi = nullptr;
	std::shared_ptr<Shared> _shared;
	std::unique_ptr<QRhiBuffer> _vertices;
	std::vector<Texture> _textures;
	std::vector<Vertex> _data;
	std::vector<Draw> _draws;
	QSize _target;

};

#ifdef QT_COMPOSITION_COPY
class Layer::Private::LastFrame final : public QPlatformCompositedLayer {
public:
	explicit LastFrame(const Private &layer)
	: _shared(layer._shared)
	, _data(layer._data)
	, _target(layer._target) {
		_parts.reserve(layer._draws.size());
		for (const auto &draw : layer._draws) {
			const auto &entry = (draw.texture < 0)
				? _shared->white
				: layer._textures[draw.texture];
			_parts.push_back({
				.pipeline = draw.blend ? _shared->blended : _shared->opaque,
				.bindings = entry.bindings,
				.texture = entry.texture,
				.snapshot = entry.snapshot,
			});
		}
	}

	void prepare(
			QRhi *rhi,
			QRhiRenderPassDescriptor *renderPass,
			QRhiResourceUpdateBatch *updates,
			const QSize &target,
			const QRect &geometry,
			const QRect &clip) override {
		const auto bytes = quint32(_data.size() * sizeof(Vertex));
		if (!bytes) {
			return;
		}
		_vertices.reset(rhi->newBuffer(
			QRhiBuffer::Immutable,
			QRhiBuffer::VertexBuffer,
			bytes));
		if (_vertices->create()) {
			updates->uploadStaticBuffer(_vertices.get(), _data.data());
		} else {
			_vertices = nullptr;
		}
	}
	void draw(QRhiCommandBuffer *cb) override {
		if (!_vertices) {
			return;
		}
		auto offset = quint32(0);
		for (const auto &part : _parts) {
			DrawQuad(
				cb,
				part.pipeline.get(),
				part.bindings.get(),
				_vertices.get(),
				std::exchange(
					offset,
					quint32(offset + kVerticesInQuad * sizeof(Vertex))),
				_target);
		}
	}

private:
	struct Part {
		std::shared_ptr<QRhiGraphicsPipeline> pipeline;
		std::shared_ptr<QRhiShaderResourceBindings> bindings;
		std::shared_ptr<QRhiTexture> texture;
		std::shared_ptr<Snapshot> snapshot;
	};

	const std::shared_ptr<Shared> _shared;
	const std::vector<Vertex> _data;
	const QSize _target;
	std::vector<Part> _parts;
	std::unique_ptr<QRhiBuffer> _vertices;

};

std::shared_ptr<QPlatformCompositedLayer> Layer::Private::lastFrame() const {
	const auto dropped = [&](const Draw &draw) {
		return (draw.texture >= int(_textures.size()))
			|| (draw.texture >= 0 && !_textures[draw.texture].bindings);
	};
	if (ranges::any_of(_draws, dropped)) {
		return nullptr;
	}
	return std::make_shared<LastFrame>(*this);
}
#endif // QT_COMPOSITION_COPY

Layer::Private::Private(not_null<Layer*> widget) : _widget(widget) {
}

Layer::Private::~Private() {
	if (_rhi) {
		_rhi->removeCleanupCallback(this);
	}
}

void Layer::Private::release() {
	_draws.clear();
	_vertices = nullptr;
	for (auto &entry : _textures) {
		entry.bindings = nullptr;
		entry.texture = nullptr;
	}
	_shared = nullptr;
	_rhi = nullptr;
	++generation;
	crl::on_main(_widget, [widget = _widget] { widget->update(); });
}

void Layer::Private::resetTexture(int index, QSize size) {
	if (int(_textures.size()) <= index) {
		_textures.resize(index + 1);
	}
	auto &entry = _textures[index];
	if (entry.size != size || entry.snapshot) {
		entry = Texture{ .size = size };
	}
	entry.uploads.clear();
}

void Layer::Private::showSnapshot(
		int index,
		std::shared_ptr<Snapshot> snapshot) {
	resetTexture(index, QSize());
	_textures[index].size = snapshot->size();
	_textures[index].snapshot = std::move(snapshot);
}

void Layer::Private::upload(int index, QPoint to, QImage image) {
	Expects(index >= 0 && index < _textures.size());

	_textures[index].uploads.emplace_back(to, std::move(image));
}

std::shared_ptr<Snapshot> Layer::Private::shareTexture(int index) {
	auto &entry = _textures[index];
	if (entry.snapshot) {
		return entry.snapshot;
	} else if (!entry.texture || !entry.uploads.empty()) {
		return nullptr;
	}
	entry.snapshot = std::shared_ptr<Snapshot>(new Snapshot(
		std::make_unique<Snapshot::Private>(
			_rhi,
			base::take(entry.texture),
			Snapshot::Private::Origin::Uploaded)));
	return entry.snapshot;
}

auto Layer::Private::AllShared() -> std::vector<std::shared_ptr<Shared>> & {
	static auto result = std::vector<std::shared_ptr<Shared>>();
	return result;
}

void Layer::Private::ReleaseMemory() {
	auto released = std::vector<QRhi*>();
	for (const auto &shared : AllShared()) {
		if (!ranges::contains(released, shared->rhi)) {
			shared->rhi->releaseCachedResources();
			released.push_back(shared->rhi);
		}
	}
}

auto Layer::Private::CreateShared(
		QRhi *rhi,
		QRhiRenderPassDescriptor *renderPass,
		QRhiResourceUpdateBatch *updates) -> std::shared_ptr<Shared> {
	auto &all = AllShared();
	auto format = renderPass->serializedFormat();
	const auto i = ranges::find_if(all, [&](const auto &shared) {
		return (shared->rhi == rhi) && (shared->format == format);
	});
	if (i != end(all)) {
		return *i;
	}
	auto result = std::make_shared<Shared>();
	result->rhi = rhi;
	result->format = std::move(format);
	result->sampler.reset(rhi->newSampler(
		QRhiSampler::Linear,
		QRhiSampler::Linear,
		QRhiSampler::None,
		QRhiSampler::ClampToEdge,
		QRhiSampler::Repeat));
	result->white.size = QSize(1, 1);
	if (!result->sampler->create()
		|| !EnsureTexture(result->white, rhi, result->sampler.get())) {
		return nullptr;
	}
	const auto pipeline = [&](bool blend) {
		return CreatePipeline(
			rhi,
			renderPass,
			result->white.bindings.get(),
			blend);
	};
	result->opaque = pipeline(false);
	result->blended = pipeline(true);
	if (!result->opaque || !result->blended) {
		return nullptr;
	}
	auto white = QImage(1, 1, QImage::Format_ARGB32_Premultiplied);
	white.fill(Qt::white);
	result->white.uploads.emplace_back(QPoint(), std::move(white));
	ApplyUploads(result->white, updates);
	if (ranges::none_of(all, [&](const auto &shared) {
		return (shared->rhi == rhi);
	})) {
		rhi->addCleanupCallback(&all, [](QRhi *rhi) {
			auto &all = AllShared();
			all.erase(ranges::remove(all, rhi, &Shared::rhi), end(all));
		});
	}
	all.push_back(result);
	return result;
}

auto Layer::Private::CreatePipeline(
		QRhi *rhi,
		QRhiRenderPassDescriptor *renderPass,
		QRhiShaderResourceBindings *bindings,
		bool blend) -> std::shared_ptr<QRhiGraphicsPipeline> {
	auto result = std::shared_ptr<QRhiGraphicsPipeline>(
		rhi->newGraphicsPipeline());
	auto target = QRhiGraphicsPipeline::TargetBlend();
	target.enable = blend;
	target.srcColor = target.srcAlpha = QRhiGraphicsPipeline::One;
	target.dstColor = target.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
	result->setTargetBlends({ target });
	result->setShaderStages({
		{
			QRhiShaderStage::Vertex,
			ShaderFromFile(u":/shaders/layer.vert.qsb"_q),
		},
		{
			QRhiShaderStage::Fragment,
			ShaderFromFile(u":/shaders/layer.frag.qsb"_q),
		},
	});
	auto layout = QRhiVertexInputLayout();
	layout.setBindings({ { sizeof(Vertex) } });
	layout.setAttributes({
		{
			0,
			0,
			QRhiVertexInputAttribute::Float2,
			offsetof(Vertex, position),
		},
		{
			0,
			1,
			QRhiVertexInputAttribute::Float2,
			offsetof(Vertex, texture),
		},
		{
			0,
			2,
			QRhiVertexInputAttribute::Float4,
			offsetof(Vertex, color),
		},
	});
	result->setVertexInputLayout(layout);
	result->setShaderResourceBindings(bindings);
	result->setRenderPassDescriptor(renderPass);
	return result->create() ? std::move(result) : nullptr;
}

bool Layer::Private::ensureTexture(Texture &entry) {
	return EnsureTexture(entry, _rhi, _shared->sampler.get());
}

bool Layer::Private::EnsureTexture(
		Texture &entry,
		QRhi *rhi,
		QRhiSampler *sampler) {
	if (entry.snapshot) {
		const auto texture = entry.snapshot->_private->texture(rhi);
		return texture
			&& (entry.bindings
				|| CreateBindings(entry, texture, rhi, sampler));
	} else if (entry.texture) {
		return true;
	} else if (entry.size.isEmpty()) {
		return false;
	}
	entry.texture.reset(rhi->newTexture(QRhiTexture::BGRA8, entry.size));
	if (!entry.texture->create()
		|| !CreateBindings(entry, entry.texture.get(), rhi, sampler)) {
		entry.texture = nullptr;
		return false;
	}
	return true;
}

bool Layer::Private::CreateBindings(
		Texture &entry,
		QRhiTexture *texture,
		QRhi *rhi,
		QRhiSampler *sampler) {
	entry.bindings.reset(rhi->newShaderResourceBindings());
	entry.bindings->setBindings({
		QRhiShaderResourceBinding::sampledTexture(
			0,
			QRhiShaderResourceBinding::FragmentStage,
			texture,
			sampler),
	});
	if (!entry.bindings->create()) {
		entry.bindings = nullptr;
		return false;
	}
	return true;
}

bool Layer::Private::ensureCreated(
		QRhi *rhi,
		QRhiRenderPassDescriptor *renderPass,
		QRhiResourceUpdateBatch *updates) {
	if (_rhi != rhi) {
		if (_rhi) {
			_rhi->removeCleanupCallback(this);
			release();
		}
		_rhi = rhi;
		_rhi->addCleanupCallback(this, [=](QRhi*) { release(); });
	}
	if (!_shared) {
		_shared = CreateShared(rhi, renderPass, updates);
	}
	return (_shared != nullptr);
}

void Layer::Private::ApplyUploads(
		Texture &entry,
		QRhiResourceUpdateBatch *updates) {
	for (auto &[to, image] : base::take(entry.uploads)) {
		auto description = QRhiTextureSubresourceUploadDescription(image);
		description.setDestinationTopLeft(to);
		updates->uploadTexture(
			entry.texture.get(),
			QRhiTextureUploadDescription({ 0, 0, description }));
	}
}

void Layer::Private::prepare(
		QRhi *rhi,
		QRhiRenderPassDescriptor *renderPass,
		QRhiResourceUpdateBatch *updates,
		const QSize &target,
		const QRect &geometry,
		const QRect &clip) {
	_draws.clear();
	_data.clear();
	_target = target;
	if (!ensureCreated(rhi, renderPass, updates)) {
		return;
	}
	for (auto &entry : _textures) {
		if (!entry.uploads.empty() && ensureTexture(entry)) {
			ApplyUploads(entry, updates);
		}
	}
	const auto up = rhi->isYUpInNDC();
	const auto limits = QRectF(clip);
	for (const auto &quad : quads) {
		auto &entry = (quad.texture < 0)
			? _shared->white
			: _textures[quad.texture];
		const auto full = quad.to.translated(geometry.topLeft());
		const auto to = full.intersected(limits);
		const auto ready = entry.snapshot
			? ensureTexture(entry)
			: (entry.texture != nullptr);
		if (!ready || to.isEmpty()) {
			continue;
		}
		const auto flip = entry.snapshot
			&& entry.snapshot->_private->rendered()
			&& rhi->isYUpInFramebuffer();
		const auto scale = QPointF(
			quad.from.width() / full.width(),
			quad.from.height() / full.height());
		const auto from = QRectF(
			quad.from.x() + (to.x() - full.x()) * scale.x(),
			quad.from.y() + (to.y() - full.y()) * scale.y(),
			to.width() * scale.x(),
			to.height() * scale.y());
		const auto alpha = float(quad.color.alphaF());
		const auto vertex = [&](float64 x, float64 y, float64 u, float64 v) {
			const auto top = 1. - 2. * y / target.height();
			_data.push_back({
				.position = {
					float(2. * x / target.width() - 1.),
					float(up ? top : -top),
				},
				.texture = {
					float(u / entry.size.width()),
					float(flip
						? (1. - v / entry.size.height())
						: (v / entry.size.height())),
				},
				.color = {
					float(quad.color.redF()) * alpha,
					float(quad.color.greenF()) * alpha,
					float(quad.color.blueF()) * alpha,
					alpha,
				},
			});
		};
		const auto topLeft = [&] {
			vertex(to.left(), to.top(), from.left(), from.top());
		};
		const auto topRight = [&] {
			vertex(to.right(), to.top(), from.right(), from.top());
		};
		const auto bottomLeft = [&] {
			vertex(to.left(), to.bottom(), from.left(), from.bottom());
		};
		topLeft();
		topRight();
		bottomLeft();
		bottomLeft();
		topRight();
		vertex(to.right(), to.bottom(), from.right(), from.bottom());
		_draws.push_back({ .texture = quad.texture, .blend = quad.blend });
	}
	const auto bytes = quint32(_data.size() * sizeof(Vertex));
	if (!bytes) {
		return;
	} else if (!_vertices || _vertices->size() < bytes) {
		_vertices.reset(rhi->newBuffer(
			QRhiBuffer::Dynamic,
			QRhiBuffer::VertexBuffer,
			bytes));
		if (!_vertices->create()) {
			_vertices = nullptr;
			_draws.clear();
			return;
		}
	}
	updates->updateDynamicBuffer(_vertices.get(), 0, bytes, _data.data());
}

void Layer::Private::draw(QRhiCommandBuffer *cb) {
	if (_draws.empty()) {
		return;
	}
	auto offset = quint32(0);
	for (const auto &draw : _draws) {
		DrawQuad(
			cb,
			(draw.blend ? _shared->blended : _shared->opaque).get(),
			((draw.texture < 0)
				? _shared->white.bindings.get()
				: _textures[draw.texture].bindings.get()),
			_vertices.get(),
			offset,
			_target);
		offset += kVerticesInQuad * sizeof(Vertex);
	}
}

void Layer::Private::punch(QPainter *painter, const QRect &rect) {
	if (whole) {
		const auto area = [](const QRect &rect) {
			return int64(rect.width()) * rect.height();
		};
		auto repainted = int64();
		const auto full = painter->deviceTransform().mapRect(rect);
		for (const auto &part : painter->paintEngine()->systemClip()) {
			repainted += area(part.intersected(full));
		}
		if (repainted * 4 >= area(full) * 3) {
			whole();
		}
	}
	if (holes) {
		holes(*painter);
	} else {
		QPlatformCompositedLayer::punch(painter, rect);
	}
}

void Layer::Private::contentDirty(const QRegion &region) {
	if (dirty) {
		dirty(region);
	}
}

bool Layer::Available() {
	return GL::WidgetsRhiSupported();
}

std::shared_ptr<Snapshot> Snapshot::Take(
		not_null<QWidget*> window,
		Layer *except) {
#ifdef QT_COMPOSITION_COPY
	const auto store = window->backingStore();
	const auto handle = store ? store->handle() : nullptr;
	const auto rhi = handle ? handle->rhi(window->windowHandle()) : nullptr;
	auto texture = rhi
		? handle->copyComposition(
			window->windowHandle(),
			except ? except->_private.get() : nullptr)
		: nullptr;
	return texture
		? std::shared_ptr<Snapshot>(new Snapshot(
			std::make_unique<Private>(
				rhi,
				std::move(texture),
				Private::Origin::Rendered)))
		: nullptr;
#else // QT_COMPOSITION_COPY
	return nullptr;
#endif // QT_COMPOSITION_COPY
}

#else // QT_COMPOSITED_LAYERS

class Snapshot::Private final {
public:
	[[nodiscard]] QSize size() const {
		return QSize();
	}
	[[nodiscard]] bool lost() const {
		return true;
	}

};

std::shared_ptr<Snapshot> Snapshot::Take(
		not_null<QWidget*> window,
		Layer *except) {
	return nullptr;
}

class Layer::Private final {
public:
	explicit Private(not_null<Layer*> widget) {
	}

	void resetTexture(int index, QSize size) {
	}
	void upload(int index, QPoint to, QImage image) {
	}
	void showSnapshot(int index, std::shared_ptr<Snapshot> snapshot) {
	}
	[[nodiscard]] std::shared_ptr<Snapshot> shareTexture(int index) {
		return nullptr;
	}
	static void ReleaseMemory() {
	}

	Fn<void(QPainter&)> holes;
	Fn<void(const QRegion&)> dirty;
	Fn<void()> whole;
	std::vector<LayerQuad> quads;
	int generation = 0;

};

bool Layer::Available() {
	return false;
}

#endif // QT_COMPOSITED_LAYERS

Snapshot::Snapshot(std::unique_ptr<Private> &&data)
: _private(std::move(data)) {
}

Snapshot::~Snapshot() = default;

QSize Snapshot::size() const {
	return _private->size();
}

bool Snapshot::lost() const {
	return _private->lost();
}

Layer::Layer(QWidget *parent, Fn<void()> render)
: RpWidget(parent)
, _render(std::move(render))
, _private(std::make_unique<Private>(this)) {
	setAttribute(Qt::WA_TransparentForMouseEvents);
#ifdef QT_COMPOSITED_LAYERS
	qt_widget_set_composited_layer(this, _private.get());
#endif // QT_COMPOSITED_LAYERS
}

Layer::~Layer() {
	showContentOf(nullptr, nullptr);
#ifdef QT_COMPOSITED_LAYERS
	qt_widget_set_composited_layer(this, nullptr);
#endif // QT_COMPOSITED_LAYERS
}

void Layer::PaintContent(
		not_null<QWidget*> content,
		QImage &image,
		QRect rect) {
#ifdef QT_COMPOSITED_LAYERS
	qt_widget_paint_content(content, &image, rect);
#endif // QT_COMPOSITED_LAYERS
}

void Layer::setPunch(Fn<void(QPainter&)> punch) {
	_private->holes = std::move(punch);
}

void Layer::setWholeRepaint(Fn<void()> requested) {
	_private->whole = std::move(requested);
}

void Layer::showContentOf(
		QWidget *content,
		Fn<void(const QRegion&)> dirty) {
	_private->dirty = std::move(dirty);
#ifdef QT_COMPOSITED_LAYERS
	if (_content) {
		qt_widget_set_content_shown_by(_content, nullptr);
	}
	if (content) {
		qt_widget_set_content_shown_by(content, this);
	}
#endif // QT_COMPOSITED_LAYERS
	_content = content;
}

void Layer::resetTexture(int index, QSize size) {
	_private->resetTexture(index, size);
}

void Layer::upload(int index, QPoint to, QImage image) {
	_private->upload(index, to, std::move(image));
}

void Layer::showSnapshot(int index, std::shared_ptr<Snapshot> snapshot) {
	_private->showSnapshot(index, std::move(snapshot));
}

std::shared_ptr<Snapshot> Layer::shareTexture(int index) {
	return _private->shareTexture(index);
}

void Layer::ReleaseMemory() {
	Private::ReleaseMemory();
}

void Layer::setQuads(std::vector<LayerQuad> quads) {
	_private->quads = std::move(quads);
}

int Layer::generation() const {
	return _private->generation;
}

void Layer::paintEvent(QPaintEvent *e) {
	if (_render) {
		_render();
	}
}

} // namespace Ui::Rhi

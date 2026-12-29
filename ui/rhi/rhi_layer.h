// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "ui/rp_widget.h"

namespace Ui::Rhi {

struct LayerQuad {
	int texture = -1;
	QRectF to;
	QRectF from;
	QColor color = QColor(255, 255, 255);
	bool blend = true;
};

class Layer;

class Snapshot final {
public:
	[[nodiscard]] static std::shared_ptr<Snapshot> Take(
		not_null<QWidget*> window,
		Layer *except = nullptr);
	~Snapshot();

	[[nodiscard]] QSize size() const;
	[[nodiscard]] bool lost() const;

private:
	friend class Layer;
	class Private;

	explicit Snapshot(std::unique_ptr<Private> &&data);

	const std::unique_ptr<Private> _private;

};

class Layer final : public RpWidget {
public:
	[[nodiscard]] static bool Available();
	static void ReleaseMemory();

	Layer(QWidget *parent, Fn<void()> render);
	~Layer();

	static void PaintContent(
		not_null<QWidget*> content,
		QImage &image,
		QRect rect);

	void setPunch(Fn<void(QPainter&)> punch);
	void setWholeRepaint(Fn<void()> requested);
	void showContentOf(QWidget *content, Fn<void(const QRegion&)> dirty);

	void resetTexture(int index, QSize size);
	void upload(int index, QPoint to, QImage image);
	void showSnapshot(int index, std::shared_ptr<Snapshot> snapshot);
	[[nodiscard]] std::shared_ptr<Snapshot> shareTexture(int index);
	void setQuads(std::vector<LayerQuad> quads);

	[[nodiscard]] int generation() const;

protected:
	void paintEvent(QPaintEvent *e) override;

private:
	friend class Snapshot;
	class Private;

	const Fn<void()> _render;
	QPointer<QWidget> _content;
	const std::unique_ptr<Private> _private;

};

} // namespace Ui::Rhi

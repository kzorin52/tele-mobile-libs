// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "base/timer.h"
#include "base/weak_ptr.h"
#include "ui/rhi/rhi_layer.h"

#include <QtGui/QRegion>

#include <array>
#include <optional>

class QPainter;
class QPaintEvent;

namespace Ui {

class ElasticScroll;
class RpWidget;

struct ScrollLayerFloating {
	uint64 key = 0;
	QRect rect;
	int state = 0;
	bool moves = false;
	bool stuck = false;
};

using ScrollLayerUnderKey = std::array<uint64, 5>;

struct ScrollLayerArgs {
	not_null<ElasticScroll*> scroll;
	not_null<RpWidget*> content;
	Fn<bool()> allowed;
	Fn<bool()> covered;
	Fn<bool()> underChanged;
	Fn<void(QPainter&, QRect)> paintUnder;
	Fn<std::optional<ScrollLayerUnderKey>()> underShared;
	Fn<std::vector<ScrollLayerFloating>()> floating;
	Fn<void(QPainter&, QRect)> paintFloating;
	Fn<std::optional<int>(int y, bool down)> prepareAhead;
	bool paintsAhead = false;
};

class ScrollLayer final : public base::has_weak_ptr {
public:
	explicit ScrollLayer(ScrollLayerArgs &&args);
	~ScrollLayer();

	[[nodiscard]] static bool Painting();
	[[nodiscard]] static bool Preparing();
	static void InvalidateAll();
	static void ReleaseMemory();
	[[nodiscard]] static bool Starting();

	void invalidate();
	void updateLater(QRect rect);
	void updateWhenIdle();
	[[nodiscard]] bool scrolling() const;
	[[nodiscard]] bool active() const {
		return _active;
	}
	[[nodiscard]] bool covers(QPaintDevice *device) const;
	[[nodiscard]] bool rendering() const;
	[[nodiscard]] float64 remainder() const;
	[[nodiscard]] int remainderPixels() const;
	void showRemainder(float64 remainder);
	void restoreRemainder(float64 remainder);

private:
	void refresh();

	struct Sprite {
		uint64 key = 0;
		QRect rect;
		int state = 0;
		bool valid = false;
		bool stuck = false;
	};

	[[nodiscard]] bool storeIs(QPaintDevice *device) const;
	void setActive(bool active);
	void render();
	void renderUnder();
	[[nodiscard]] bool takeSharedUnder();
	void shareUnder();
	void renderContent();
	void renderPart(QRect part);
	void renderFloating();
	void updateAllLater();
	void dropContent();
	void renderLate(crl::profile_time till);
	bool renderAhead(QRect visible);
	void prepareAhead(QRect visible);
	void contentDirty(const QRegion &region);
	[[nodiscard]] QImage acquireImage(QSize size);
	[[nodiscard]] int ringHeight() const;
	void moved();
	void showRestoredRemainder();
	[[nodiscard]] QRect ringRect(QRect visible) const;
	void clear();

	const ScrollLayerArgs _args;
	QObject _context;
	QPointer<Rhi::Layer> _layer;
	QSize _size;
	QRegion _valid;
	std::vector<QRect> _placed;
	std::vector<Sprite> _sprites;
	std::vector<QRect> _late;
	base::Timer _idleTimer;
	crl::time _movedAt = 0;
	int _movedTo = 0;
	float64 _restoredRemainder = 0.;
	int _preparedTill = 0;
	bool _movingDown = false;
	bool _covered = false;
	bool _parentRepainted = false;
	QImage _buffer;
	int _generation = -1;
	int _ratio = 0;
	bool _underValid = false;
	bool _underShared = false;
	bool _active = false;
	bool _switching = false;
	bool _scrollAlive = true;
	bool _rendering = false;

};

} // namespace Ui

// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "base/basic_types.h"

#include <QtCore/QByteArray>
#include <QtCore/QRect>
#include <QtGui/QImage>

#include <vector>

namespace Lottie {

class LoopFrames final {
public:
	LoopFrames() = default;
	LoopFrames(const LoopFrames &) = delete;
	LoopFrames &operator=(const LoopFrames &) = delete;
	~LoopFrames();

	[[nodiscard]] bool read(QImage &to, int index);
	void store(const QImage &frame, int index, int count);

private:
	enum class State : uchar {
		Waiting,
		Filling,
		Ready,
		Disabled,
	};
	struct Frame {
		QByteArray data;
		QRect changed;
	};

	void start(QSize size, int count);
	void reset(State state);
	void account(int64 bytes);
	[[nodiscard]] QRect findChanged(const uint32 *now) const;

	std::vector<Frame> _frames;
	std::vector<uint32> _previous;
	std::vector<uint32> _delta;
	QByteArray _compressed;
	QSize _size;
	int64 _bytes = 0;
	int _count = 0;
	int _next = 0;
	int _loops = 0;
	int _generation = 0;
	State _state = State::Waiting;

};

} // namespace Lottie

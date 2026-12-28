// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "lottie/details/lottie_loop_frames.h"

#include "lottie/lottie_common.h"

#include <lz4.h>

#include <atomic>

namespace Lottie {
namespace {

constexpr auto kMaxLoopBytes = int64(32 * 1024 * 1024);
constexpr auto kMaxTotalBytes = int64(64 * 1024 * 1024);
constexpr auto kEstimateAfterFrames = 8;

std::atomic<int64> TotalBytes = 0;
std::atomic<int> Generation = 0;

[[nodiscard]] bool Continuous(const QImage &image) {
	return (image.bytesPerLine() == image.width() * sizeof(uint32));
}

} // namespace

LoopFrames::~LoopFrames() {
	account(-_bytes);
}

void LoopFrames::account(int64 bytes) {
	_bytes += bytes;
	TotalBytes += bytes;
}

void LoopFrames::reset(State state) {
	account(-_bytes);
	_frames = {};
	_previous = {};
	_delta = {};
	_compressed = {};
	_size = {};
	_next = 0;
	_loops = 0;
	_generation = Generation;
	_state = state;
}

void LoopFrames::start(QSize size, int count) {
	const auto pixels = size_t(size.width()) * size.height();
	_state = State::Filling;
	_size = size;
	_count = count;
	_next = 0;
	_frames.reserve(count);
	_previous.assign(pixels, 0);
	_delta.resize(pixels);
	_compressed.resize(LZ4_compressBound(pixels * sizeof(uint32)));
	account(2 * pixels * sizeof(uint32));
}

QRect LoopFrames::findChanged(const uint32 *now) const {
	const auto width = _size.width();
	const auto height = _size.height();
	const auto same = [&](int y) {
		return !memcmp(
			now + size_t(y) * width,
			_previous.data() + size_t(y) * width,
			width * sizeof(uint32));
	};
	auto top = 0;
	while (top != height && same(top)) {
		++top;
	}
	if (top == height) {
		return {};
	}
	auto bottom = height;
	while (same(bottom - 1)) {
		--bottom;
	}
	auto left = width;
	auto right = 0;
	for (auto y = top; y != bottom; ++y) {
		const auto a = now + size_t(y) * width;
		const auto b = _previous.data() + size_t(y) * width;
		for (auto x = 0; x != left; ++x) {
			if (a[x] != b[x]) {
				left = x;
				break;
			}
		}
		for (auto x = width; x != right; --x) {
			if (a[x - 1] != b[x - 1]) {
				right = x;
				break;
			}
		}
	}
	return QRect(left, top, right - left, bottom - top);
}

void LoopFrames::store(const QImage &frame, int index, int count) {
	if (_generation != Generation) {
		reset(State::Waiting);
	}
	if (_state == State::Ready || _state == State::Disabled) {
		return;
	} else if (_state == State::Filling
		&& (index != _next || frame.size() != _size || count != _count)) {
		reset(State::Waiting);
	}
	if (_state == State::Waiting) {
		if (index || ++_loops < 2) {
			return;
		} else if (count < 2 || !Continuous(frame)) {
			reset(State::Disabled);
			return;
		}
		start(frame.size(), count);
	}
	const auto now = reinterpret_cast<const uint32*>(frame.constBits());
	const auto changed = findChanged(now);
	auto data = QByteArray();
	if (!changed.isEmpty()) {
		const auto width = changed.width();
		auto delta = _delta.data();
		for (auto y = 0; y != changed.height(); ++y) {
			const auto offset = size_t(changed.y() + y) * _size.width()
				+ changed.x();
			const auto from = now + offset;
			const auto was = _previous.data() + offset;
			for (auto x = 0; x != width; ++x) {
				delta[x] = from[x] ^ was[x];
				was[x] = from[x];
			}
			delta += width;
		}
		const auto size = LZ4_compress_default(
			reinterpret_cast<const char*>(_delta.data()),
			_compressed.data(),
			int((delta - _delta.data()) * sizeof(uint32)),
			_compressed.size());
		if (size <= 0) {
			reset(State::Disabled);
			return;
		}
		data = QByteArray(_compressed.constData(), size);
	}
	account(data.size());
	_frames.push_back({ std::move(data), changed });
	++_next;
	const auto buffers = int64(2 * _previous.size() * sizeof(uint32));
	const auto stored = _bytes - buffers;
	const auto estimate = (_next < kEstimateAfterFrames)
		? stored
		: (stored * _count / _next);
	if (estimate > kMaxLoopBytes || TotalBytes > kMaxTotalBytes) {
		reset(State::Disabled);
	} else if (_next == _count) {
		_state = State::Ready;
		_next = 0;
		_compressed = {};
	}
}

bool LoopFrames::read(QImage &to, int index) {
	if (_state != State::Ready) {
		return false;
	} else if (_generation != Generation
		|| to.size() != _size
		|| !Continuous(to)) {
		reset(State::Waiting);
		return false;
	} else if (!index) {
		std::fill(_previous.begin(), _previous.end(), 0);
	} else if (index != _next) {
		_next = 0;
		return false;
	}
	const auto &frame = _frames[index];
	const auto &changed = frame.changed;
	if (!changed.isEmpty()) {
		const auto width = changed.width();
		const auto bytes = int(width * changed.height() * sizeof(uint32));
		if (LZ4_decompress_safe(
				frame.data.constData(),
				reinterpret_cast<char*>(_delta.data()),
				frame.data.size(),
				bytes) != bytes) {
			reset(State::Disabled);
			return false;
		}
		auto delta = _delta.data();
		for (auto y = 0; y != changed.height(); ++y) {
			const auto line = _previous.data()
				+ size_t(changed.y() + y) * _size.width()
				+ changed.x();
			for (auto x = 0; x != width; ++x) {
				line[x] ^= delta[x];
			}
			delta += width;
		}
	}
	memcpy(to.bits(), _previous.data(), _previous.size() * sizeof(uint32));
	_next = (index + 1) % _count;
	return true;
}

void ReleaseLoopFrames() {
	++Generation;
}

} // namespace Lottie

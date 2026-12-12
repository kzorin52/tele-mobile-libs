// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/platform/win/ui_window_shadow_win.h"

#include "ui/rp_widget.h"
#include "ui/platform/win/ui_window_win.h"
#include "base/platform/base_platform_info.h"
#include "styles/style_widgets.h"

#include <QtGui/QPainter>
#include <QtGui/QScreen>
#include <QtWidgets/QApplication>

#include <windowsx.h>

// WM_POINTER support from Windows 8 onwards (WINVER >= 0x0602)
#ifndef WM_POINTERUPDATE
#  define WM_NCPOINTERUPDATE 0x0241
#  define WM_NCPOINTERDOWN   0x0242
#  define WM_NCPOINTERUP     0x0243
#  define WM_POINTERUPDATE   0x0245
#  define WM_POINTERDOWN     0x0246
#  define WM_POINTERUP       0x0247
#  define WM_POINTERENTER    0x0249
#  define WM_POINTERLEAVE    0x024A
#  define WM_POINTERACTIVATE 0x024B
#  define WM_POINTERCAPTURECHANGED 0x024C
#  define WM_POINTERWHEEL    0x024E
#  define WM_POINTERHWHEEL   0x024F
#endif // WM_POINTERUPDATE

namespace Ui {
namespace Platform {
namespace {

constexpr auto kCornerReferenceSide = 1000;

base::flat_map<HWND, not_null<WindowShadow*>> ShadowByHandle;

[[nodiscard]] const std::vector<int> &RoundedCornerInsets(int radius) {
	static auto cache = base::flat_map<int, std::vector<int>>();
	static const auto empty = std::vector<int>();
	if (const auto i = cache.find(radius); i != end(cache)) {
		return i->second;
	}
	const auto side = kCornerReferenceSide + 1;
	const auto reference = (radius > 0 && radius * 2 < kCornerReferenceSide)
		? CreateRoundRectRgn(0, 0, side, side, radius * 2, radius * 2)
		: nullptr;
	if (!reference) {
		return empty;
	}
	auto insets = std::vector<int>(radius);
	for (auto y = 0; y != radius; ++y) {
		auto x = 0;
		while (x < radius && !PtInRegion(reference, x, y)) {
			++x;
		}
		insets[y] = x;
	}
	DeleteObject(reference);
	return cache.emplace(radius, std::move(insets)).first->second;
}

} // namespace

HRGN CreateRoundedWindowRegion(int width, int height, int radius) {
	const auto &insets = RoundedCornerInsets(radius);
	const auto rows = int(insets.size());
	if (!rows || width <= 2 * rows || height <= 2 * rows) {
		return nullptr;
	}
	auto rects = std::vector<RECT>();
	rects.reserve(2 * rows + 1);
	for (auto y = 0; y != rows; ++y) {
		rects.push_back({ insets[y], y, width - insets[y], y + 1 });
	}
	rects.push_back({ 0, rows, width, height - rows });
	for (auto y = rows; y != 0; --y) {
		const auto inset = insets[y - 1];
		rects.push_back({ inset, height - y, width - inset, height - y + 1 });
	}
	const auto bytes = rects.size() * sizeof(RECT);
	auto buffer = std::vector<char>(sizeof(RGNDATAHEADER) + bytes);
	const auto data = reinterpret_cast<RGNDATA*>(buffer.data());
	data->rdh.dwSize = sizeof(RGNDATAHEADER);
	data->rdh.iType = RDH_RECTANGLES;
	data->rdh.nCount = DWORD(rects.size());
	data->rdh.nRgnSize = DWORD(bytes);
	data->rdh.rcBound = { 0, 0, width, height };
	memcpy(data->Buffer, rects.data(), bytes);
	return ExtCreateRegion(nullptr, DWORD(buffer.size()), data);
}

WindowShadow::WindowShadow(
	not_null<RpWidget*> window,
	QColor color,
	int radius)
: _window(window)
, _radius(radius) {
	setColor(color);

	window->winIdValue(
	) | rpl::on_next([=](WId id) {
		destroy();
		_handle = reinterpret_cast<HWND>(id);
		create();
	}, _lifetime);
}

WindowShadow::~WindowShadow() {
	destroy();
}

void WindowShadow::setColor(QColor value) {
	_r = value.red();
	_g = value.green();
	_b = value.blue();
	if (working()) {
		updateColor();
	}
}

void WindowShadow::updateColor() {
	if (_radius) {
		initRounding();
	}
	auto brush = getBrush(_alphas[0]);
	for (auto i = 0; i != 4; ++i) {
		auto graphics = Gdiplus::Graphics(_contexts[i]);
		graphics.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
		if ((i % 2) && _h || !(i % 2) && _w) {
			const auto width = (i % 2) ? _size : _w;
			const auto height = (i % 2) ? _h : _size;
			graphics.FillRectangle(&brush, 0, 0, width, height);
		}
	}
	initCorners();

	_x = _y = _w = _h = 0;
	update(Change::Moved | Change::Resized);
}

bool WindowShadow::working() const {
	return (_handle != nullptr) && (_handles[0] != nullptr);
}

void WindowShadow::destroy() {
	for (int i = 0; i < 4; ++i) {
		if (_contexts[i]) {
			DeleteDC(_contexts[i]);
			_contexts[i] = nullptr;
		}
		if (_bitmaps[i]) {
			DeleteObject(_bitmaps[i]);
			_bitmaps[i] = nullptr;
		}
		if (_handles[i]) {
			ShadowByHandle.remove(_handles[i]);
			DestroyWindow(_handles[i]);
			_handles[i] = nullptr;
		}
	}
	if (_screenContext) {
		ReleaseDC(nullptr, _screenContext);
		_screenContext = nullptr;
	}
}

void WindowShadow::create() {
	if (!_handle) {
		return;
	}

	initBlend();

	_fullsize = st::windowShadow.width();
	_shift = st::windowShadowShift;
	auto cornersImage = QImage(
		QSize(_fullsize, _fullsize),
		QImage::Format_ARGB32_Premultiplied);
	cornersImage.fill(QColor(0, 0, 0));
	{
		QPainter p(&cornersImage);
		p.setCompositionMode(QPainter::CompositionMode_Source);
		st::windowShadow.paint(p, 0, 0, _fullsize, QColor(255, 255, 255));
	}
	if (style::RightToLeft()) {
		cornersImage = cornersImage.mirrored(true, false);
	}
	const auto pixels = cornersImage.bits();
	const auto pixel = [&](int x, int y) {
		if (x < 0 || y < 0) {
			return 0;
		}
		const auto data = pixels
			+ (cornersImage.bytesPerLine() * y)
			+ (sizeof(uint32) * x);
		return int(data[0]);
	};

	_metaSize = _fullsize + 2 * _shift;
	_alphas.clear();
	_colors.clear();
	_alphas.reserve(_metaSize);
	_colors.reserve(_metaSize * _metaSize);
	for (auto j = 0; j != _metaSize; ++j) {
		for (auto i = 0; i != _metaSize; ++i) {
			const auto value = pixel(i - 2 * _shift, j - 2 * _shift);
			_colors.push_back(uchar(std::max(value, 1)));
		}
	}
	auto previous = uchar(0);
	for (auto i = 0; i != _metaSize; ++i) {
		const auto alpha = _colors[(_metaSize - 1) * _metaSize + i];
		if (alpha < previous) {
			break;
		}
		_alphas.push_back(alpha);
		previous = alpha;
	}
	_size = _alphas.size() - 2 * _shift;

	Gdiplus::GdiplusStartupInput gdiplusStartupInput;
	ULONG_PTR gdiplusToken;
	Gdiplus::Status gdiRes = Gdiplus::GdiplusStartup(
		&gdiplusToken,
		&gdiplusStartupInput,
		NULL);

	if (gdiRes != Gdiplus::Ok) {
		return;
	}

	_screenContext = GetDC(nullptr);
	if (!_screenContext) {
		return;
	}

	const auto avail = QApplication::primaryScreen()->availableGeometry();
	_widthMax = std::max(avail.width(), 1);
	_heightMax = std::max(avail.height(), 1);

	static const auto instance = (HINSTANCE)GetModuleHandle(nullptr);
	static const auto className = u"WindowShadow"_q;
	static const auto wcharClassName = className.toStdWString();
	static const auto registered = [] {
		auto wc = WNDCLASSEX();
		wc.cbSize = sizeof(wc);
		wc.style = 0;
		wc.lpfnWndProc = WindowCallback;
		wc.cbClsExtra = 0;
		wc.cbWndExtra = 0;
		wc.hInstance = instance;
		wc.hIcon = 0;
		wc.hCursor = 0;
		wc.hbrBackground = 0;
		wc.lpszMenuName = NULL;
		wc.lpszClassName = wcharClassName.c_str();
		wc.hIconSm = 0;
		return RegisterClassEx(&wc) ? true : false;
	}();
	if (!registered) {
		return;
	}
	for (auto i = 0; i != 4; ++i) {
		_handles[i] = CreateWindowEx(
			WS_EX_LAYERED | WS_EX_TOOLWINDOW,
			wcharClassName.c_str(),
			0,
			WS_POPUP,
			0,
			0,
			0,
			0,
			0,
			0,
			instance,
			0);
		if (!_handles[i]) {
			destroy();
			return;
		}
		ShadowByHandle.emplace(_handles[i], this);
		SetWindowLongPtr(_handles[i], GWLP_HWNDPARENT, (LONG_PTR)_handle);

		_contexts[i] = CreateCompatibleDC(_screenContext);
		if (!_contexts[i]) {
			destroy();
			return;
		}

		const auto width = (i % 2) ? (_size + _radius) : _widthMax;
		const auto height = (i % 2) ? _heightMax : _size;
		_bitmaps[i] = CreateCompatibleBitmap(_screenContext, width, height);
		if (!_bitmaps[i]) {
			return;
		}

		SelectObject(_contexts[i], _bitmaps[i]);
	}
	updateColor();
}

void WindowShadow::initCorners(Directions directions) {
	const auto hor = (directions & Direction::Horizontal);
	const auto ver = (directions & Direction::Vertical);
	auto graphics0 = Gdiplus::Graphics(_contexts[0]);
	auto graphics1 = Gdiplus::Graphics(_contexts[1]);
	auto graphics2 = Gdiplus::Graphics(_contexts[2]);
	auto graphics3 = Gdiplus::Graphics(_contexts[3]);
	graphics0.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
	graphics1.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
	graphics2.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
	graphics3.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);

	auto brush = getBrush(_alphas[0]);
	if (hor) {
		graphics0.FillRectangle(&brush, 0, 0, _fullsize - (_size - _shift), 2 * _shift);
	}

	if (ver) {
		graphics1.FillRectangle(&brush, 0, 0, _size, 2 * _shift);
		graphics3.FillRectangle(&brush, 0, 0, _size, 2 * _shift);
		graphics1.FillRectangle(&brush, _size - _shift, 2 * _shift, _shift, _fullsize);
		graphics3.FillRectangle(&brush, 0, 2 * _shift, _shift, _fullsize);
	}

	if (hor) {
		for (int j = 2 * _shift; j < _size; ++j) {
			for (int k = 0; k < _fullsize - (_size - _shift); ++k) {
				brush.SetColor(getColor(_colors[j * _metaSize + k + (_size + _shift)]));
				graphics0.FillRectangle(&brush, k, j, 1, 1);
				graphics2.FillRectangle(&brush, k, _size - (j - 2 * _shift) - 1, 1, 1);
			}
		}
		for (int j = _size; j < _size + 2 * _shift; ++j) {
			for (int k = 0; k < _fullsize - (_size - _shift); ++k) {
				brush.SetColor(getColor(_colors[j * _metaSize + k + (_size + _shift)]));
				graphics2.FillRectangle(&brush, k, _size - (j - 2 * _shift) - 1, 1, 1);
			}
		}
	}
	if (ver) {
		for (int j = 2 * _shift; j < _fullsize + 2 * _shift; ++j) {
			for (int k = _shift; k < _size; ++k) {
				brush.SetColor(getColor(_colors[j * _metaSize + (k + _shift)]));
				graphics1.FillRectangle(&brush, _size - k - 1, j, 1, 1);
				graphics3.FillRectangle(&brush, k, j, 1, 1);
			}
		}
	}
}

void WindowShadow::verCorners(int h, Gdiplus::Graphics *pgraphics1, Gdiplus::Graphics *pgraphics3) {
	auto brush = getBrush(_alphas[0]);
	pgraphics1->FillRectangle(&brush, _size - _shift, h - _fullsize, _shift, _fullsize);
	pgraphics3->FillRectangle(&brush, 0, h - _fullsize, _shift, _fullsize);
	for (int j = 0; j < _fullsize; ++j) {
		for (int k = _shift; k < _size; ++k) {
			brush.SetColor(getColor(_colors[(j + 2 * _shift) * _metaSize + k + _shift]));
			pgraphics1->FillRectangle(&brush, _size - k - 1, h - j - 1, 1, 1);
			pgraphics3->FillRectangle(&brush, k, h - j - 1, 1, 1);
		}
	}
}

void WindowShadow::horCorners(int w, Gdiplus::Graphics *pgraphics0, Gdiplus::Graphics *pgraphics2) {
	auto brush = getBrush(_alphas[0]);
	pgraphics0->FillRectangle(&brush, w - 2 * _size - (_fullsize - (_size - _shift)), 0, _fullsize - (_size - _shift), 2 * _shift);
	for (int j = 2 * _shift; j < _size; ++j) {
		for (int k = 0; k < _fullsize - (_size - _shift); ++k) {
			brush.SetColor(getColor(_colors[j * _metaSize + k + (_size + _shift)]));
			pgraphics0->FillRectangle(&brush, w - 2 * _size - k - 1, j, 1, 1);
			pgraphics2->FillRectangle(&brush, w - 2 * _size - k - 1, _size - (j - 2 * _shift) - 1, 1, 1);
		}
	}
	for (int j = _size; j < _size + 2 * _shift; ++j) {
		for (int k = 0; k < _fullsize - (_size - _shift); ++k) {
			brush.SetColor(getColor(_colors[j * _metaSize + k + (_size + _shift)]));
			pgraphics2->FillRectangle(&brush, w - 2 * _size - k - 1, _size - (j - 2 * _shift) - 1, 1, 1);
		}
	}
}

Gdiplus::Color WindowShadow::getColor(uchar alpha) const {
	return Gdiplus::Color(BYTE(::Platform::IsWindows11OrGreater() ? 1 : alpha), _r, _g, _b);
}

Gdiplus::SolidBrush WindowShadow::getBrush(uchar alpha) const {
	return Gdiplus::SolidBrush(getColor(alpha));
}

Gdiplus::Pen WindowShadow::getPen(uchar alpha) const {
	return Gdiplus::Pen(getColor(alpha));
}

void WindowShadow::update(Changes changes, WINDOWPOS *pos) {
	if (!working()) {
		return;
	}

	if (changes == Changes(Change::Activate)) {
		for (int i = 0; i < 4; ++i) {
			SetWindowPos(_handles[i], _handle, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
		}
		return;
	}

	if (changes & Change::Hidden) {
		if (!_hidden) {
			for (int i = 0; i < 4; ++i) {
				_hidden = true;
				ShowWindow(_handles[i], SW_HIDE);
			}
		}
		return;
	}
	if (_window->isHidden()) {
		return;
	}

	int x = _x, y = _y, w = _w, h = _h;
	if (pos && (!(pos->flags & SWP_NOMOVE) || !(pos->flags & SWP_NOSIZE) || !(pos->flags & SWP_NOREPOSITION))) {
		if (!(pos->flags & SWP_NOMOVE)) {
			x = pos->x - _size;
			y = pos->y - _size;
		} else if (pos->flags & SWP_NOSIZE) {
			for (int i = 0; i < 4; ++i) {
				SetWindowPos(_handles[i], _handle, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
			}
			return;
		}
		if (!(pos->flags & SWP_NOSIZE)) {
			w = pos->cx + 2 * _size;
			h = pos->cy + 2 * _size;
		}
	} else {
		RECT r;
		GetWindowRect(_handle, &r);
		x = r.left - _size;
		y = r.top - _size;
		w = r.right + _size - x;
		h = r.bottom + _size - y;
	}
	if (h < 2 * _fullsize + 2 * _shift) {
		h = 2 * _fullsize + 2 * _shift;
	}
	if (w < 2 * (_fullsize + _shift)) {
		w = 2 * (_fullsize + _shift);
	}

	if (w != _w) {
		const auto corner = _tileSize ? (_tileSize - _size) : (_fullsize - (_size - _shift));
		int from = (_w > 2 * (_fullsize + _shift)) ? (_w - 2 * _size - corner) : corner;
		int to = w - 2 * _size - corner;
		if (w > _widthMax) {
			from = corner;
			do {
				_widthMax *= 2;
			} while (w > _widthMax);
			for (int i = 0; i < 4; i += 2) {
				const auto old = _bitmaps[i];
				_bitmaps[i] = CreateCompatibleBitmap(_screenContext, _widthMax, _size);
				SelectObject(_contexts[i], _bitmaps[i]);
				DeleteObject(old);
			}
			initCorners(Direction::Horizontal);
		}
		Gdiplus::Graphics graphics0(_contexts[0]);
		Gdiplus::Graphics graphics2(_contexts[2]);
		graphics0.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
		graphics2.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
		auto brush = getBrush(_alphas[0]);
		if (to > from) {
			graphics0.FillRectangle(&brush, from, 0, to - from, 2 * _shift);
			for (int i = 2 * _shift; i < _size; ++i) {
				auto pen = getPen(_alphas[i]);
				graphics0.DrawLine(&pen, from, i, to, i);
				graphics2.DrawLine(&pen, from, _size - (i - 2 * _shift) - 1, to, _size - (i - 2 * _shift) - 1);
			}
			for (int i = _size; i < _size + 2 * _shift; ++i) {
				auto pen = getPen(_alphas[i]);
				graphics2.DrawLine(&pen, from, _size - (i - 2 * _shift) - 1, to, _size - (i - 2 * _shift) - 1);
			}
		}
		if (_w > w) {
			graphics0.FillRectangle(&brush, w - _size - _fullsize - _shift, 0, _fullsize - (_size - _shift), _size);
			graphics2.FillRectangle(&brush, w - _size - _fullsize - _shift, 0, _fullsize - (_size - _shift), _size);
		}
		horCorners(w, &graphics0, &graphics2);
		if (_tileSize) {
			paintRoundedHorizontal(w, &graphics0, &graphics2);
		}
		POINT p0 = { x + _size, y }, p2 = { x + _size, y + h - _size }, f = { 0, 0 };
		SIZE s = { w - 2 * _size, _size };
		updateWindow(0, &p0, &s);
		updateWindow(2, &p2, &s);
	} else if (x != _x || y != _y) {
		POINT p0 = { x + _size, y }, p2 = { x + _size, y + h - _size };
		updateWindow(0, &p0);
		updateWindow(2, &p2);
	} else if (h != _h) {
		POINT p2 = { x + _size, y + h - _size };
		updateWindow(2, &p2);
	}

	if (h != _h) {
		const auto top = _tileSize ? _tileSize : (_fullsize + 2 * _shift);
		const auto bottom = _tileSize ? _tileSize : _fullsize;
		int from = (_h > 2 * _fullsize + 2 * _shift) ? (_h - bottom) : top;
		int to = h - bottom;
		if (h > _heightMax) {
			from = top;
			do {
				_heightMax *= 2;
			} while (h > _heightMax);
			for (int i = 1; i < 4; i += 2) {
				const auto old = _bitmaps[i];
				_bitmaps[i] = CreateCompatibleBitmap(_contexts[i], _size + _radius, _heightMax);
				SelectObject(_contexts[i], _bitmaps[i]);
				DeleteObject(old);
			}
			initCorners(Direction::Vertical);
		}
		Gdiplus::Graphics graphics1(_contexts[1]), graphics3(_contexts[3]);
		graphics1.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
		graphics3.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
		if (_radius) {
			graphics1.TranslateTransform(Gdiplus::REAL(_radius), 0);
		}

		auto brush = getBrush(_alphas[0]);
		if (to > from) {
			graphics1.FillRectangle(&brush, _size - _shift, from, _shift, to - from);
			graphics3.FillRectangle(&brush, 0, from, _shift, to - from);
			for (int i = 2 * _shift; i < _size + _shift; ++i) {
				auto pen = getPen(_alphas[i]);
				graphics1.DrawLine(&pen, _size + _shift - i - 1, from, _size + _shift - i - 1, to);
				graphics3.DrawLine(&pen, i - _shift, from, i - _shift, to);
			}
		}
		if (_h > h) {
			graphics1.FillRectangle(&brush, 0, h - _fullsize, _size, _fullsize);
			graphics3.FillRectangle(&brush, 0, h - _fullsize, _size, _fullsize);
		}
		verCorners(h, &graphics1, &graphics3);
		if (_tileSize) {
			paintRoundedVertical(h, from, to, &graphics1, &graphics3);
		}

		POINT p1 = { x + w - _size - sideOverlap(), y }, p3 = { x, y }, f = { 0, 0 };
		SIZE s = { _size + sideOverlap(), h };
		updateWindow(1, &p1, &s);
		updateWindow(3, &p3, &s);
	} else if (x != _x || y != _y) {
		POINT p1 = { x + w - _size - sideOverlap(), y }, p3 = { x, y };
		updateWindow(1, &p1);
		updateWindow(3, &p3);
	} else if (w != _w) {
		POINT p1 = { x + w - _size - sideOverlap(), y };
		updateWindow(1, &p1);
	}
	_x = x;
	_y = y;
	_w = w;
	_h = h;

	if (_hidden && (changes & Change::Shown)) {
		for (int i = 0; i < 4; ++i) {
			SetWindowPos(
				_handles[i],
				_handle,
				0,
				0,
				0,
				0,
				SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW | SWP_NOACTIVATE);
		}
		_hidden = false;
	}
}

void WindowShadow::initBlend() {
	_blend.AlphaFormat = AC_SRC_ALPHA;
	_blend.SourceConstantAlpha = 255;
	_blend.BlendFlags = 0;
	_blend.BlendOp = AC_SRC_OVER;
}

void WindowShadow::updateWindow(int i, POINT *p, SIZE *s) {
	static POINT f = { 0, 0 };
	if (s) {
		auto from = (i == 1) ? POINT{ _radius - sideOverlap(), 0 } : f;
		UpdateLayeredWindow(
			_handles[i],
			(s ? _screenContext : nullptr),
			p,
			s,
			(s ? _contexts[i] : nullptr),
			(s ? (&from) : nullptr),
			_noKeyColor,
			&_blend,
			ULW_ALPHA);
	} else {
		SetWindowPos(
			_handles[i],
			0,
			p->x,
			p->y,
			0,
			0,
			SWP_NOACTIVATE | SWP_NOSIZE | SWP_NOZORDER);
	}
}

void WindowShadow::setResizeEnabled(bool enabled) {
	_resizeEnabled = enabled;
}

int WindowShadow::radius() const {
	return _radius;
}

void WindowShadow::setRadius(int radius) {
	if (_radius == radius) {
		return;
	}
	_radius = radius;
	if (!working()) {
		return;
	}
	for (auto i = 1; i < 4; i += 2) {
		const auto bitmap = CreateCompatibleBitmap(
			_screenContext,
			_size + _radius,
			_heightMax);
		if (!bitmap) {
			continue;
		}
		SelectObject(_contexts[i], bitmap);
		DeleteObject(_bitmaps[i]);
		_bitmaps[i] = bitmap;
	}
	if (!_radius) {
		_tileSize = 0;
		_tiles = {};
		_tilePixels = {};
	}
	updateColor();
}

void WindowShadow::setRounded(bool rounded) {
	if (_rounded == rounded) {
		return;
	}
	_rounded = rounded;
	if (!_tileSize) {
		return;
	}
	fillNotches();
	if (working()) {
		_h = 0;
		if (!_hidden) {
			update(Change::Moved | Change::Resized);
		}
	}
}

int WindowShadow::sideOverlap() const {
	return _rounded ? _radius : 0;
}

void WindowShadow::initRounding() {
	const auto zone = _fullsize - _size + 2 * _shift + _radius;
	_tileSize = _size + zone;
	for (auto i = 0; i != 4; ++i) {
		const auto right = (i & 1) != 0;
		const auto bottom = (i & 2) != 0;
		auto &pixels = _tilePixels[i];
		_tiles[i] = nullptr;
		pixels.assign(_tileSize * _tileSize, Gdiplus::ARGB());
		for (auto y = 0; y != _tileSize; ++y) {
			const auto b = bottom ? (y - zone) : (_size - 1 - y);
			for (auto x = 0; x != _tileSize; ++x) {
				const auto a = right ? (x - zone) : (_size - 1 - x);
				if (a >= 0 || b >= 0) {
					pixels[y * _tileSize + x] = roundedPixel(a, b, bottom);
				}
			}
		}
		_tiles[i] = std::make_unique<Gdiplus::Bitmap>(
			_tileSize,
			_tileSize,
			_tileSize * int(sizeof(Gdiplus::ARGB)),
			PixelFormat32bppARGB,
			reinterpret_cast<BYTE*>(pixels.data()));
	}
	fillNotches();
}

void WindowShadow::fillNotches() {
	const auto zone = _tileSize - _size;
	const auto &insets = RoundedCornerInsets(_radius);
	const auto rows = std::min(int(insets.size()), _radius);
	for (auto i = 0; i != 4; ++i) {
		const auto right = (i & 1) != 0;
		const auto bottom = (i & 2) != 0;
		auto &pixels = _tilePixels[i];
		for (auto b = -_radius; b != 0; ++b) {
			const auto y = bottom ? (b + zone) : (_size - 1 - b);
			const auto row = -1 - b;
			const auto inset = (_rounded && row < rows) ? insets[row] : 0;
			for (auto a = -_radius; a != 0; ++a) {
				const auto x = right ? (a + zone) : (_size - 1 - a);
				pixels[y * _tileSize + x] = (-1 - a < inset)
					? roundedPixel(a, b, bottom)
					: Gdiplus::ARGB();
			}
		}
	}
}

void WindowShadow::paintRoundedHorizontal(
		int w,
		Gdiplus::Graphics *pgraphics0,
		Gdiplus::Graphics *pgraphics2) {
	const auto zone = _tileSize - _size;
	const auto right = w - 2 * _size - zone;
	drawTile(pgraphics0, 0, 0, 0, QRect(_size, 0, zone, _size));
	drawTile(pgraphics0, 1, right, 0, QRect(0, 0, zone, _size));
	drawTile(pgraphics2, 2, 0, 0, QRect(_size, zone, zone, _size));
	drawTile(pgraphics2, 3, right, 0, QRect(0, zone, zone, _size));
}

void WindowShadow::paintRoundedVertical(
		int h,
		int from,
		int to,
		Gdiplus::Graphics *pgraphics1,
		Gdiplus::Graphics *pgraphics3) {
	const auto zone = _tileSize - _size;
	auto clear = Gdiplus::SolidBrush(Gdiplus::Color(0, 0, 0, 0));
	const auto clearStrip = [&](int top, int height) {
		pgraphics1->FillRectangle(&clear, -_radius, top, _radius, height);
		pgraphics3->FillRectangle(&clear, _size, top, _radius, height);
	};
	clearStrip(0, _size);
	clearStrip(h - _size, _size);
	if (to > from) {
		clearStrip(from, to - from);
	}
	const auto lower = h - _tileSize;
	const auto strip = zone - _radius;
	drawTile(pgraphics3, 0, 0, 0, QRect(0, 0, _size, _tileSize));
	drawTile(pgraphics3, 0, _size, _size, QRect(_size, _size, _radius, zone));
	drawTile(pgraphics3, 2, 0, lower, QRect(0, 0, _size, _tileSize));
	drawTile(pgraphics3, 2, _size, lower, QRect(_size, 0, _radius, zone));
	drawTile(pgraphics1, 1, 0, 0, QRect(zone, 0, _size, _tileSize));
	drawTile(pgraphics1, 1, -_radius, _size, QRect(strip, _size, _radius, zone));
	drawTile(pgraphics1, 3, 0, lower, QRect(zone, 0, _size, _tileSize));
	drawTile(pgraphics1, 3, -_radius, lower, QRect(strip, 0, _radius, zone));
}

void WindowShadow::drawTile(
		Gdiplus::Graphics *graphics,
		int corner,
		int left,
		int top,
		QRect from) {
	graphics->SetInterpolationMode(Gdiplus::InterpolationModeNearestNeighbor);
	graphics->SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
	graphics->DrawImage(
		_tiles[corner].get(),
		Gdiplus::Rect(left, top, from.width(), from.height()),
		from.x(),
		from.y(),
		from.width(),
		from.height(),
		Gdiplus::UnitPixel);
}

int WindowShadow::squareAlpha(int a, int b, bool bottom) const {
	if (a < 0 && b < 0) {
		if (a >= b) {
			a = 0;
		} else {
			b = 0;
		}
	}
	const auto x = std::max(_size + _shift - 1 - a, 0);
	const auto y = std::max(_size - 1 - b + (bottom ? 2 * _shift : 0), 0);
	if (x < _metaSize && y < _metaSize) {
		return _colors[y * _metaSize + x];
	}
	const auto profile = std::min(x, y);
	return (profile < int(_alphas.size())) ? _alphas[profile] : 1;
}

Gdiplus::ARGB WindowShadow::roundedPixel(int a, int b, bool bottom) const {
	const auto radius = float64(_radius);
	const auto px = a + 0.5;
	const auto py = b + 0.5;
	const auto nx = std::min(px, -radius);
	const auto ny = std::min(py, -radius);
	const auto vx = px - nx;
	const auto vy = py - ny;
	const auto distance = std::sqrt(vx * vx + vy * vy);
	const auto scale = (distance > radius)
		? ((distance - radius) / distance)
		: 0.;
	const auto sx = nx + radius + vx * scale - 0.5;
	const auto sy = ny + radius + vy * scale - 0.5;
	const auto x = int(std::floor(sx));
	const auto y = int(std::floor(sy));
	const auto fx = sx - x;
	const auto fy = sy - y;
	const auto value = squareAlpha(x, y, bottom) * (1. - fx) * (1. - fy)
		+ squareAlpha(x + 1, y, bottom) * fx * (1. - fy)
		+ squareAlpha(x, y + 1, bottom) * (1. - fx) * fy
		+ squareAlpha(x + 1, y + 1, bottom) * fx * fy;
	const auto alpha = std::clamp(int(std::round(value)), 1, 255);
	return getColor(uchar(alpha)).GetValue();
}

LRESULT CALLBACK WindowShadow::WindowCallback(
		HWND hwnd,
		UINT msg,
		WPARAM wParam,
		LPARAM lParam) {
	const auto i = ShadowByHandle.find(hwnd);
	return (i != end(ShadowByHandle))
		? i->second->windowCallback(hwnd, msg, wParam, lParam)
		: DefWindowProc(hwnd, msg, wParam, lParam);
}

LRESULT WindowShadow::windowCallback(
		HWND hwnd,
		UINT msg,
		WPARAM wParam,
		LPARAM lParam) {
	if (!working()) {
		return DefWindowProc(hwnd, msg, wParam, lParam);
	}

	switch (msg) {
	case WM_CLOSE:
		_window->close();
		return 0;

	case WM_NCHITTEST: {
		if (!_resizeEnabled) {
			return HTNOWHERE;
		}
		const auto yPos = GET_Y_LPARAM(lParam);
		if (hwnd == _handles[0]) {
			return HTTOP;
		} else if (hwnd == _handles[1]) {
			return (yPos < _y + _size + sideOverlap())
				? HTTOPRIGHT
				: (yPos >= _y + _h - _size - sideOverlap())
				? HTBOTTOMRIGHT
				: HTRIGHT;
		} else if (hwnd == _handles[2]) {
			return HTBOTTOM;
		} else if (hwnd == _handles[3]) {
			return (yPos < _y + _size + sideOverlap())
				? HTTOPLEFT
				: (yPos >= _y + _h - _size - sideOverlap())
				? HTBOTTOMLEFT
				: HTLEFT;
		} else {
			Unexpected("Handle in WindowShadow::windowCallback.");
		}
	} break;

	case WM_NCACTIVATE:
		return DefWindowProc(hwnd, msg, wParam, lParam);

	case WM_NCLBUTTONDOWN:
	case WM_NCLBUTTONUP:
	case WM_NCLBUTTONDBLCLK:
	case WM_NCMBUTTONDOWN:
	case WM_NCMBUTTONUP:
	case WM_NCMBUTTONDBLCLK:
	case WM_NCRBUTTONDOWN:
	case WM_NCRBUTTONUP:
	case WM_NCRBUTTONDBLCLK:
	case WM_NCXBUTTONDOWN:
	case WM_NCXBUTTONUP:
	case WM_NCXBUTTONDBLCLK:
	case WM_NCMOUSEHOVER:
	case WM_NCMOUSELEAVE:
	case WM_NCMOUSEMOVE:
	case WM_NCPOINTERUPDATE:
	case WM_NCPOINTERDOWN:
	case WM_NCPOINTERUP:
		if (msg == WM_NCLBUTTONDOWN) {
			::SetForegroundWindow(_handle);
		}
		return SendMessage(_handle, msg, wParam, lParam);
	case WM_ACTIVATE:
		if (wParam == WA_ACTIVE) {
			if ((HWND)lParam != _handle) {
				::SetForegroundWindow(hwnd);
				::SetWindowPos(
					_handle,
					hwnd,
					0,
					0,
					0,
					0,
					SWP_NOMOVE | SWP_NOSIZE);
			}
		}
		return DefWindowProc(hwnd, msg, wParam, lParam);
	default:
		return DefWindowProc(hwnd, msg, wParam, lParam);
	}
}

} // namespace Platform
} // namespace Ui

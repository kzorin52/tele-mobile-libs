// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "base/platform/win/base_windows_rpcndr_h.h"
#include "base/platform/win/base_windows_gdiplus_h.h"
#include "base/flags.h"

class QColor;
class QRect;

namespace Ui {

class RpWidget;

namespace Platform {

[[nodiscard]] HRGN CreateRoundedWindowRegion(
	int width,
	int height,
	int radius);

class WindowShadow final {
public:
	WindowShadow(not_null<RpWidget*> window, QColor color, int radius = 0);
	~WindowShadow();

	enum class Change {
		Moved = (1 << 0),
		Resized = (1 << 1),
		Activate = (1 << 2),
		Deactivate = (1 << 3),
		Hidden = (1 << 4),
		Shown = (1 << 5),
	};
	friend inline constexpr bool is_flag_type(Change) { return true; };
	using Changes = base::flags<Change>;

	void setColor(QColor color);
	void update(Changes changes, WINDOWPOS *pos = nullptr);
	void updateWindow(int i, POINT *p, SIZE *s = nullptr);
	void setResizeEnabled(bool enabled);
	[[nodiscard]] int radius() const;
	void setRadius(int radius);
	void setRounded(bool rounded);

private:
	enum class Direction {
		Horizontal = (1 << 0),
		Vertical = (1 << 1),
		All = Horizontal | Vertical,
	};
	friend inline constexpr bool is_flag_type(Direction) { return true; };
	using Directions = base::flags<Direction>;

	static LRESULT CALLBACK WindowCallback(
		HWND hwnd,
		UINT msg,
		WPARAM wParam,
		LPARAM lParam);

	LRESULT windowCallback(
		HWND hwnd,
		UINT msg,
		WPARAM wParam,
		LPARAM lParam);
	[[nodiscard]] bool working() const;
	void destroy();
	void create();
	void initBlend();
	void updateColor();
	void initCorners(Directions directions = Direction::All);
	void verCorners(int h, Gdiplus::Graphics *pgraphics1, Gdiplus::Graphics *pgraphics3);
	void horCorners(int w, Gdiplus::Graphics *pgraphics0, Gdiplus::Graphics *pgraphics2);
	[[nodiscard]] Gdiplus::Color getColor(uchar alpha) const;
	[[nodiscard]] Gdiplus::SolidBrush getBrush(uchar alpha) const;
	[[nodiscard]] Gdiplus::Pen getPen(uchar alpha) const;
	[[nodiscard]] int sideOverlap() const;
	void initRounding();
	void fillNotches();
	void paintRoundedHorizontal(
		int w,
		Gdiplus::Graphics *pgraphics0,
		Gdiplus::Graphics *pgraphics2);
	void paintRoundedVertical(
		int h,
		int from,
		int to,
		Gdiplus::Graphics *pgraphics1,
		Gdiplus::Graphics *pgraphics3);
	void drawTile(
		Gdiplus::Graphics *graphics,
		int corner,
		int left,
		int top,
		QRect from);
	[[nodiscard]] int squareAlpha(int a, int b, bool bottom) const;
	[[nodiscard]] Gdiplus::ARGB roundedPixel(int a, int b, bool bottom) const;

	const not_null<RpWidget*> _window;
	int _radius = 0;
	HWND _handle = nullptr;

	int _x = 0;
	int _y = 0;
	int _w = 0;
	int _h = 0;
	int _metaSize = 0;
	int _fullsize = 0;
	int _size = 0;
	int _shift = 0;
	std::vector<BYTE> _alphas;
	std::vector<BYTE> _colors;

	bool _hidden = true;
	bool _resizeEnabled = true;
	bool _rounded = false;

	int _tileSize = 0;
	std::array<std::vector<Gdiplus::ARGB>, 4> _tilePixels;
	std::array<std::unique_ptr<Gdiplus::Bitmap>, 4> _tiles;

	HWND _handles[4] = { nullptr };
	HDC _contexts[4] = { nullptr };
	HBITMAP _bitmaps[4] = { nullptr };
	HDC _screenContext = nullptr;
	int _widthMax = 0;
	int _heightMax = 0;
	BLENDFUNCTION _blend;

	BYTE _r = 0;
	BYTE _g = 0;
	BYTE _b = 0;
	COLORREF _noKeyColor = RGB(255, 255, 255);

	rpl::lifetime _lifetime;

};

} // namespace Platform
} // namespace Ui

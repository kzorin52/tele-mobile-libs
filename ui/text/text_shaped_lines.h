// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "ui/style/style_core.h"

#include <private/qfontengine_p.h>
#include <private/qtextengine_p.h>

namespace Ui::Text {

using ShapedLineKey = QVarLengthArray<char16_t, 512>;

struct ShapedLine {
	struct Part {
		QScriptItem item;
		int length = 0;
		int blockIndex = 0;
		style::font font;
		QExplicitlySharedDataPointer<QFontEngine> engine;
	};

	std::vector<int> positions;
	std::vector<Part> parts;
	std::vector<int> visualOrder;
	std::vector<unsigned short> logClusters;
	std::vector<char> glyphsData;
	int glyphsCount = 0;
	int first = 0;

	[[nodiscard]] QGlyphLayout glyphs(const QScriptItem &item) const;
	[[nodiscard]] bool valid() const;
};

[[nodiscard]] bool OnlyLeftToRight(const QChar *text, int length);

[[nodiscard]] QFontEngine *FontEngineFor(
	const QFont &font,
	const QScriptItem &item);

[[nodiscard]] std::shared_ptr<const ShapedLine> FindShapedLine(
	const ShapedLineKey &key);
void RememberShapedLine(
	const ShapedLineKey &key,
	std::shared_ptr<const ShapedLine> line);

} // namespace Ui::Text

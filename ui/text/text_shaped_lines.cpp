// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/text/text_shaped_lines.h"

#include "ui/text/text_shaper.h"

#include <QtCore/QThread>
#include <private/qfont_p.h>

#include <list>
#include <unordered_map>

namespace Ui::Text {
namespace {

constexpr auto kMaxBytes = 1024 * 1024;
constexpr auto kMaxLineBytes = 64 * 1024;

struct Entry {
	std::vector<char16_t> key;
	std::shared_ptr<const ShapedLine> line;
	size_t hash = 0;
	int bytes = 0;
};

struct Cache {
	std::list<Entry> list;
	std::unordered_map<size_t, std::list<Entry>::iterator> map;
	int bytes = 0;

	void remove(std::list<Entry>::iterator i) {
		bytes -= i->bytes;
		map.erase(i->hash);
		list.erase(i);
	}
};

[[nodiscard]] Cache &Lines() {
	static auto Result = Cache();
	return Result;
}

[[nodiscard]] size_t KeyHash(const ShapedLineKey &key) {
	return qHashBits(key.constData(), key.size() * sizeof(char16_t));
}

[[nodiscard]] int CountBytes(
		const ShapedLineKey &key,
		const ShapedLine &line) {
	return int(sizeof(Entry)
		+ sizeof(ShapedLine)
		+ 8 * sizeof(void*)
		+ key.size() * sizeof(char16_t)
		+ line.positions.size() * sizeof(int)
		+ line.parts.size() * sizeof(ShapedLine::Part)
		+ line.visualOrder.size() * sizeof(int)
		+ line.logClusters.size() * sizeof(unsigned short)
		+ line.glyphsData.size());
}

} // namespace

QGlyphLayout ShapedLine::glyphs(const QScriptItem &item) const {
	return QGlyphLayout(
		const_cast<char*>(glyphsData.data()),
		glyphsCount
	).mid(item.glyph_data_offset, item.num_glyphs);
}

bool ShapedLine::valid() const {
	return ranges::all_of(parts, [](const Part &part) {
		return !part.engine
			|| (FontEngineFor(part.font->f, part.item) == part.engine.data());
	});
}

bool OnlyLeftToRight(const QChar *text, int length) {
	const auto from = reinterpret_cast<const char16_t*>(text);
	const auto till = from + length;
	auto high = false;
	for (auto i = from; i != till; ++i) {
		high |= (*i >= 0x0590);
	}
	return !high || std::all_of(from, till, [](char16_t ch) {
		return (ch < 0x0590)
			|| (ch >= 0x0900 && ch < 0x200E)
			|| (ch >= 0x2010 && ch < 0x202A)
			|| (ch >= 0x202F && ch < 0x2066)
			|| (ch >= 0x2070 && ch < 0xD802)
			|| (ch >= 0xD804 && ch < 0xD83A)
			|| (ch >= 0xD83C && ch < 0xFB1D)
			|| (ch >= 0xFE00 && ch < 0xFE70);
	});
}

QFontEngine *FontEngineFor(const QFont &font, const QScriptItem &item) {
	return QFontPrivate::get(font)->engineForScript(item.analysis.script);
}

std::shared_ptr<const ShapedLine> FindShapedLine(const ShapedLineKey &key) {
	if (!QThread::isMainThread()) {
		return nullptr;
	}
	auto &cache = Lines();
	const auto i = cache.map.find(KeyHash(key));
	if (i == end(cache.map)
		|| !ranges::equal(i->second->key, key)) {
		return nullptr;
	} else if (!i->second->line->valid()) {
		cache.remove(i->second);
		return nullptr;
	}
	cache.list.splice(begin(cache.list), cache.list, i->second);
	return i->second->line;
}

void RememberShapedLine(
		const ShapedLineKey &key,
		std::shared_ptr<const ShapedLine> line) {
	const auto bytes = CountBytes(key, *line);
	if (bytes > kMaxLineBytes || !QThread::isMainThread()) {
		return;
	}
	auto &cache = Lines();
	const auto hash = KeyHash(key);
	if (const auto i = cache.map.find(hash); i != end(cache.map)) {
		cache.remove(i->second);
	}
	cache.list.push_front({
		.key = { key.begin(), key.end() },
		.line = std::move(line),
		.hash = hash,
		.bytes = bytes,
	});
	cache.map.emplace(hash, begin(cache.list));
	cache.bytes += bytes;
	while (cache.bytes > kMaxBytes) {
		cache.remove(std::prev(end(cache.list)));
	}
}

void ClearShapedLines() {
	Lines() = Cache();
}

} // namespace Ui::Text

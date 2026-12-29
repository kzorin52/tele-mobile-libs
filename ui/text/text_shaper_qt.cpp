// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/text/text_shaper.h"

#include "ui/text/text_block.h"
#include "ui/text/text_bidi_algorithm.h"
#include "ui/text/text_shaped_lines.h"
#include "ui/text/text_stack_engine.h"
#include "styles/style_basic.h"

#include <private/qfontengine_p.h>

#include <new>
#include <optional>
#include <type_traits>

namespace Ui::Text {
namespace {

// Grapheme boundaries are where a caret may go, and a cluster is what the
// shaper drew as one glyph, so a cut must be at both.
[[nodiscard]] int GraphemeEnd(
		const QCharAttributes *attributes,
		int from,
		int till) {
	for (auto i = from + 1; i < till; ++i) {
		if (attributes[i].graphemeBoundary) {
			return i;
		}
	}
	return till;
}

// A cluster can map to several glyphs, and the first one's advance is not the
// width of the whole thing, so the advances of all of them are summed up.
[[nodiscard]] QFixed GlyphsAdvance(
		const QGlyphLayout &glyphs,
		int from,
		int till) {
	auto result = QFixed();
	for (auto i = from; i != till; ++i) {
		result += glyphs.effectiveAdvance(i);
	}
	return result;
}

void InitTextItemWithScriptItem(QTextItemInt &ti, const QScriptItem &si) {
	// explicitly initialize flags so that initFontAttributes can be called
	// multiple times on the same TextItem
	ti.flags = { };
	if (si.analysis.bidiLevel % 2)
		ti.flags |= QTextItem::RightToLeft;
	ti.ascent = si.ascent;
	ti.descent = si.descent;

	if (ti.charFormat.hasProperty(QTextFormat::TextUnderlineStyle)) {
		ti.underlineStyle = ti.charFormat.underlineStyle();
	} else if (ti.charFormat.boolProperty(QTextFormat::FontUnderline)
		|| ti.f->underline()) {
		ti.underlineStyle = QTextCharFormat::SingleUnderline;
	}

	// compat
	if (ti.underlineStyle == QTextCharFormat::SingleUnderline)
		ti.flags |= QTextItem::Underline;

	if (ti.f->overline() || ti.charFormat.fontOverline())
		ti.flags |= QTextItem::Overline;
	if (ti.f->strikeOut() || ti.charFormat.fontStrikeOut())
		ti.flags |= QTextItem::StrikeOut;
}

// WHY: taken when an item is handed out and kept with it: by then the line
// is shaped and its attributes are computed, which is all that moves the
// memory of the engine - and the glyphs with it.
struct ItemView {
	const QChar *chars = nullptr;
	const QScriptItem *si = nullptr;

	// Both are shifted so that index zero is the first character of the item.
	const unsigned short *logClusters = nullptr;
	const QCharAttributes *attributes = nullptr;

	QGlyphLayout glyphs;
	int length = 0;
};

[[nodiscard]] const ItemView &View(const std::byte *storage) {
	return *std::launder(reinterpret_cast<const ItemView*>(storage));
}

} // namespace

// Counted from the bytes Paragraph has room for: QScriptAnalysis is 8 in MSVC
constexpr auto kInlineAnalysis = (16 * 1024) / sizeof(QScriptAnalysis);

struct Paragraph::State {
	struct Pending {
		const String *t = nullptr;
		int length = 0;
		int blockIndexHint = 0;
		int blockIndexLimit = -1;
	};

	void process(bool baseRtl);
	void process();

	QVarLengthArray<QScriptAnalysis, kInlineAnalysis> analysis;
	int position = 0;
	Pending pending;
	bool onlyLeftToRight = false;
};

struct LineShaper::Backend {
	Backend(
		not_null<const String*> t,
		Paragraph &paragraph,
		int offset,
		const QString &text,
		int blockIndexHint,
		int blockIndexLimit)
	: t(t)
	, paragraph(paragraph.state())
	, offset(offset)
	, text(text)
	, blockIndexHint(blockIndexHint)
	, blockIndexLimit(blockIndexLimit) {
	}

	[[nodiscard]] StackEngine &engine();
	[[nodiscard]] QTextEngine &wrapped() {
		return engine().wrapped();
	}
	[[nodiscard]] const ShapedLine *lookup();
	void fillKey(int firstBlock);
	void remember();

	[[nodiscard]] int itemLength(int item);
	[[nodiscard]] const QScriptItem &item(int index);
	[[nodiscard]] ItemView view(int index);

	const not_null<const String*> t;
	Paragraph::State &paragraph;
	const int offset = 0;
	const QString &text;
	const int blockIndexHint = 0;
	const int blockIndexLimit = -1;

	std::optional<StackEngine> stack;
	std::shared_ptr<const ShapedLine> cached;
	ShapedLineKey key;
	int firstBlock = 0;
	bool lookedUp = false;

	int first = 0;
	int count = 0;
	QVarLengthArray<int> visualOrder;
	QVarLengthArray<int> blockIndices;
	const QCharAttributes *attributes = nullptr;

	// The one this item was shaped with, kept because the engine moves its
	// font on to the next block and would hand out a different one later.
	// A glyph of a font that merges fallbacks carries the index of the one it
	// came from, and that index means nothing to any other font's engine.
	QVarLengthArray<QExplicitlySharedDataPointer<QFontEngine>> fontEngines;
};

Fixed ShapedItem::width() const {
	return width(0, _length);
}

Fixed ShapedItem::width(int fromOffset, int tillOffset) const {
	if (fromOffset >= tillOffset) {
		// An empty range of characters is an empty range of glyphs, and not
		// the rest of the item - which is what the end of it maps to.
		return {};
	}
	const auto &entry = View(_view);
	const auto from = entry.logClusters[fromOffset];
	const auto till = (tillOffset < entry.length)
		? entry.logClusters[tillOffset]
		: entry.si->num_glyphs;
	return Fixed::FromRaw(GlyphsAdvance(entry.glyphs, from, till).value());
}

int ShapedItem::clusterEnd(int offset, int tillOffset) const {
	const auto &entry = View(_view);
	for (auto i = offset + 1; i < tillOffset; ++i) {
		if (entry.logClusters[i] != entry.logClusters[offset]) {
			return i;
		}
	}
	return tillOffset;
}

int ShapedItem::cutEnd(int offset, int tillOffset) const {
	Expects(View(_view).attributes != nullptr);

	const auto &entry = View(_view);
	auto result = GraphemeEnd(entry.attributes, offset, tillOffset);
	while (result < tillOffset
		&& entry.logClusters[result] == entry.logClusters[offset]) {
		result = GraphemeEnd(entry.attributes, result, tillOffset);
	}
	return result;
}

ShapedItem::Hit ShapedItem::hitTest(
		Fixed xFixed,
		int fromOffset,
		int tillOffset) const {
	Expects(View(_view).attributes != nullptr);

	const auto x = QFixed::fromFixed(xFixed.raw());
	const auto &entry = View(_view);
	const auto glyphsEnd = (tillOffset < entry.length)
		? entry.logClusters[tillOffset]
		: entry.si->num_glyphs;
	auto position = _rtl
		? QFixed::fromFixed(width(fromOffset, tillOffset).raw())
		: QFixed();
	auto letters = QVarLengthArray<int, 16>();
	for (auto ch = fromOffset; ch < tillOffset;) {
		// A caret only goes before or after a whole visible letter, and
		// letters that share a glyph - a ligature, a consonant with its matra
		// - have no width of their own, so they take an equal share of the one
		// they are drawn as, which is how a point maps back to a position.
		const auto clusterEnd = this->clusterEnd(ch, tillOffset);
		const auto width = GlyphsAdvance(
			entry.glyphs,
			entry.logClusters[ch],
			(clusterEnd < tillOffset)
				? entry.logClusters[clusterEnd]
				: glyphsEnd);
		letters.clear();
		for (auto i = ch; i != clusterEnd; ++i) {
			if (entry.attributes[i].graphemeBoundary) {
				letters.push_back(i);
			}
		}
		if (letters.isEmpty()) {
			letters.push_back(ch);
		}
		// Every boundary is measured from where the cluster begins. Adding an
		// equal share letter by letter would drop what the division leaves
		// over, and that remainder would push everything after it: a line of
		// ligatures walks away from the text it is being compared with.
		const auto count = int(letters.size());
		const auto origin = position;
		const auto at = [&](int part, int of) {
			const auto shift = width * part / of;
			return _rtl ? (origin - shift) : (origin + shift);
		};
		for (auto k = 0; k != count; ++k) {
			const auto from = letters[k];
			const auto till = (k + 1 != count) ? letters[k + 1] : clusterEnd;
			const auto edge = at(k + 1, count);
			const auto inside = _rtl ? (x >= edge) : (x < edge);
			if (inside) {
				const auto middle = at(2 * k + 1, 2 * count);
				const auto before = _rtl ? (x >= middle) : (x < middle);
				return { before ? from : (till - 1), !before };
			}
		}
		position = _rtl ? (origin - width) : (origin + width);
		ch = clusterEnd;
	}
	return (tillOffset > fromOffset)
		? Hit{ tillOffset - 1, true }
		: Hit{ fromOffset, false };
}

void ShapedItem::draw(
		QPainter &p,
		QPointF at,
		int fromOffset,
		int tillOffset,
		const QFont &font) const {
	if (fromOffset >= tillOffset) {
		return;
	}
	const auto &entry = View(_view);
	const auto glyphsStart = entry.logClusters[fromOffset];
	const auto glyphsEnd = (tillOffset < entry.length)
		? entry.logClusters[tillOffset]
		: entry.si->num_glyphs;
	if (glyphsEnd <= glyphsStart) {
		// A half of a middle elision can come out with no letter of its own:
		// the ellipsis is drawn either way, and half a letter is worse than
		// none.
		return;
	}
	auto item = QTextItemInt();
	item.glyphs = entry.glyphs.mid(glyphsStart, glyphsEnd - glyphsStart);
	item.f = &font;
	item.chars = entry.chars + fromOffset;
	item.num_chars = tillOffset - fromOffset;
	const auto &backend = _shaper->backend();
	item.fontEngine = (backend.cached
		? backend.cached->parts[_index].engine
		: backend.fontEngines[_index]).data();
	item.logClusters = entry.logClusters + fromOffset;
	item.width = QFixed::fromFixed(width(fromOffset, tillOffset).raw());
	item.justified = false;
	InitTextItemWithScriptItem(item, *entry.si);
	if (!item.width) {
		item.flags &= ~QTextItem::Underline;
		item.underlineStyle = QTextCharFormat::NoUnderline;
	}
	p.drawTextItem(at, item);
}

bool ShapedItem::invisibleAt(int offset) const {
	const auto &entry = View(_view);
	if (offset < 0 || offset >= entry.length) {
		return false;
	}
	const auto glyph = entry.logClusters[offset];
	return (glyph < entry.si->num_glyphs)
		&& entry.glyphs.attributes[glyph].dontPrint;
}

Fixed ShapedItem::rightBearingBefore(int offset) const {
	const auto &entry = View(_view);
	if (offset <= 0 || offset > entry.length) {
		return {};
	}
	const auto glyph = entry.logClusters[offset - 1];
	const auto &backend = _shaper->backend();
	const auto &fontEngine = backend.cached
		? backend.cached->parts[_index].engine
		: backend.fontEngines[_index];
	if (glyph >= entry.si->num_glyphs || !fontEngine) {
		return {};
	}
	auto bearing = qreal();
	fontEngine->getGlyphBearings(
		entry.glyphs.glyphs[glyph],
		0,
		&bearing);
	// Right bearing is negative when a glyph sticks out to the right, and
	// only that case is interesting: nothing is gained by a glyph that ends
	// before its advance does.
	return Fixed::FromRaw(
		std::min(QFixed::fromReal(bearing), QFixed(0)).value());
}

Paragraph::Paragraph() {
	static_assert(sizeof(State) <= sizeof(_storage));
	static_assert(alignof(State) <= alignof(std::max_align_t));
	new (_storage) State;
}

Paragraph::~Paragraph() {
	state().~State();
}

Paragraph::State &Paragraph::state() {
	return *std::launder(reinterpret_cast<State*>(_storage));
}

const Paragraph::State &Paragraph::state() const {
	return *std::launder(reinterpret_cast<const State*>(_storage));
}

void Paragraph::clear() {
	state().analysis.resize(0);
	state().pending = {};
}

bool Paragraph::ready() const {
	return state().pending.t || !state().analysis.isEmpty();
}

std::shared_ptr<void> Paragraph::shared() const {
	return nullptr;
}

void Paragraph::adopt(std::shared_ptr<void> shared) {
}

void Paragraph::resolve(
		not_null<const String*> t,
		int position,
		int length,
		bool baseRtl,
		int blockIndexHint,
		int blockIndexLimit,
		qreal ratio) {
	// The private engine lays out and draws in logical units either way, so
	// the ratio of the device is not its business.
	if (ready()) {
		return;
	}
	// Kept even for an empty paragraph: the lines of it still ask for their
	// place in the analysis, and the answer is "at the start of nothing".
	state().position = position;
	if (!length) {
		return;
	}
	state().pending = {
		.t = t,
		.length = length,
		.blockIndexHint = blockIndexHint,
		.blockIndexLimit = blockIndexLimit,
	};
	state().onlyLeftToRight = !baseRtl
		&& OnlyLeftToRight(t->_text.constData() + position, length);
	if (!state().onlyLeftToRight) {
		state().process(baseRtl);
	}
}

void Paragraph::State::process(bool baseRtl) {
	const auto [t, length, hint, limit] = base::take(pending);
	analysis.resize(length);
	auto bidi = BidiAlgorithm(
		t->_text.constData() + position,
		analysis.data(),
		length,
		baseRtl,
		begin(t->_blocks) + hint,
		(limit >= 0) ? (begin(t->_blocks) + limit) : end(t->_blocks),
		position);
	bidi.process();
}

void Paragraph::State::process() {
	if (pending.t) {
		process(false);
	}
}

void Paragraph::elide(int position, int count, bool baseRtl) {
	state().process();
	state().onlyLeftToRight = false;
	auto &analysis = state().analysis;
	const auto length = position + count;
	if (length > analysis.size()) {
		analysis.resize(length);
	}
	const auto level = (length > count)
		? analysis[length - count - 1].bidiLevel
		: uchar(baseRtl ? 1 : 0);
	for (auto i = count; i > 0; --i) {
		analysis[length - i].bidiLevel = level;
	}
}

StackEngine &LineShaper::Backend::engine() {
	if (!stack) {
		paragraph.process();
		stack.emplace(
			t,
			offset,
			text,
			gsl::span(paragraph.analysis).subspan(offset - paragraph.position),
			blockIndexHint,
			blockIndexLimit);
	}
	return *stack;
}

void LineShaper::Backend::fillKey(int firstBlock) {
	const auto length = int(text.size());
	const auto till = offset + length;
	const auto &blocks = t->_blocks;
	const auto limit = (blockIndexLimit >= 0)
		? blockIndexLimit
		: int(blocks.size());
	const auto font = quintptr(t->_st->font.get());
	for (auto shift = 0; shift != sizeof(font) * 8; shift += 16) {
		key.push_back(char16_t(font >> shift));
	}
	key.push_back(char16_t(length));
	key.push_back(char16_t((style::RightToLeft() ? 1 : 0)
		| (paragraph.onlyLeftToRight ? 2 : 0)));
	for (auto i = firstBlock; i != limit; ++i) {
		const auto block = blocks[i].get();
		const auto position = int(block->position());
		if (i != firstBlock && position >= till) {
			break;
		}
		const auto type = block->type();
		const auto width = (type == TextBlockType::Text
			|| type == TextBlockType::Newline)
			? 0
			: block->objectWidth();
		key.push_back(char16_t(std::max(position - offset, 0)));
		key.push_back(char16_t(type));
		key.push_back(char16_t(block->flags().value()));
		key.push_back(char16_t(width));
		key.push_back(char16_t(width >> 16));
	}
	if (!paragraph.onlyLeftToRight) {
		const auto from = offset - paragraph.position;
		for (auto i = 0; i != length; ++i) {
			key.push_back(char16_t(paragraph.analysis[from + i].bidiLevel));
		}
	}
	const auto chars = reinterpret_cast<const char16_t*>(text.constData());
	key.append(chars, length);
}

const ShapedLine *LineShaper::Backend::lookup() {
	if (!lookedUp) {
		lookedUp = true;
		const auto length = int(text.size());
		if (!stack && length > 0 && length < 1024) {
			const auto &blocks = t->_blocks;
			firstBlock = (blockIndexHint < blocks.size()
				&& blocks[blockIndexHint]->position() <= offset)
				? blockIndexHint
				: 0;
			while (firstBlock + 1 != blocks.size()
				&& blocks[firstBlock + 1]->position() <= offset) {
				++firstBlock;
			}
			fillKey(firstBlock);
			cached = FindShapedLine(key);
		}
	}
	return cached.get();
}

void LineShaper::Backend::remember() {
	auto &e = wrapped();
	const auto &list = e.layoutData->items;
	auto line = std::make_shared<ShapedLine>();
	line->first = first;
	line->visualOrder = { visualOrder.begin(), visualOrder.end() };
	line->positions.reserve(list.size());
	for (const auto &item : list) {
		line->positions.push_back(item.position);
	}
	for (auto i = 0; i != count; ++i) {
		line->glyphsCount += list[first + i].num_glyphs;
	}
	line->glyphsData.resize(line->glyphsCount * QGlyphLayout::SpaceNeeded);
	line->logClusters.resize(text.size());
	line->parts.reserve(count);
	auto to = QGlyphLayout(line->glyphsData.data(), line->glyphsCount);
	for (auto i = 0; i != count; ++i) {
		const auto &item = list[first + i];
		const auto length = itemLength(first + i);
		const auto from = e.shapedGlyphs(&item);
		const auto glyphs = int(item.num_glyphs);
		std::copy_n(from.offsets, glyphs, to.offsets);
		std::copy_n(from.glyphs, glyphs, to.glyphs);
		std::copy_n(from.advances, glyphs, to.advances);
		std::copy_n(from.justifications, glyphs, to.justifications);
		std::copy_n(from.attributes, glyphs, to.attributes);
		std::copy_n(
			e.logClusters(&item),
			length,
			line->logClusters.data() + item.position);
		const auto block = t->_blocks[blockIndices[i]].get();
		line->parts.push_back({
			.item = item,
			.length = length,
			.blockIndex = blockIndices[i] - firstBlock,
			.font = WithFlags(t->_st->font, block->flags()),
			.engine = fontEngines[i],
		});
		line->parts.back().item.glyph_data_offset = line->glyphsCount
			- to.numGlyphs;
		to = to.mid(glyphs);
	}
	RememberShapedLine(key, std::move(line));
}

int LineShaper::Backend::itemLength(int item) {
	const auto &e = wrapped();
	const auto &list = e.layoutData->items;
	const auto next = (item + 1 < int(list.size()))
		? list[item + 1].position
		: int(e.layoutData->string.size());
	return next - list[item].position;
}

const QScriptItem &LineShaper::Backend::item(int index) {
	return cached
		? cached->parts[index].item
		: wrapped().layoutData->items[first + index];
}

ItemView LineShaper::Backend::view(int index) {
	const auto &si = item(index);
	if (cached) {
		return {
			.chars = text.constData() + si.position,
			.si = &si,
			.logClusters = cached->logClusters.data() + si.position,
			.glyphs = cached->glyphs(si),
			.length = cached->parts[index].length,
		};
	}
	auto &e = wrapped();
	return {
		.chars = e.layoutData->string.constData() + si.position,
		.si = &si,
		.logClusters = e.logClusters(&si),
		.attributes = attributes ? (attributes + si.position) : nullptr,
		.glyphs = e.shapedGlyphs(&si),
		.length = itemLength(first + index),
	};
}

LineShaper::LineShaper(
	not_null<const String*> t,
	Paragraph &paragraph,
	int offset,
	const QString &text,
	int blockIndexHint,
	int blockIndexLimit) {
	static_assert(sizeof(Backend) <= sizeof(_storage));
	static_assert(alignof(Backend) <= alignof(std::max_align_t));
	new (_storage) Backend(
		t,
		paragraph,
		offset,
		text,
		blockIndexHint,
		blockIndexLimit);
}

LineShaper::~LineShaper() {
	backend().~Backend();
}

LineShaper::Backend &LineShaper::backend() {
	return *std::launder(reinterpret_cast<Backend*>(_storage));
}

const LineShaper::Backend &LineShaper::backend() const {
	return *std::launder(reinterpret_cast<const Backend*>(_storage));
}

bool LineShaper::OutlivesPaint() {
	return false;
}

int LineShaper::itemCount() const {
	return backend().count;
}

Item LineShaper::item(int index) const {
	auto &backend = const_cast<Backend&>(this->backend());
	const auto &si = backend.item(index);
	return {
		.position = si.position,
		.length = (backend.cached
			? backend.cached->parts[index].length
			: backend.itemLength(backend.first + index)),
		.width = Fixed::FromRaw(si.width.value()),
		.ascent = si.ascent.toInt(),
		.descent = si.descent.toInt(),
		.blockIndex = (backend.cached
			? (backend.firstBlock + backend.cached->parts[index].blockIndex)
			: backend.blockIndices[index]),
		.bidiLevel = uchar(si.analysis.bidiLevel),
		.object = (si.analysis.flags >= QScriptAnalysis::TabOrObject),
		.newline = (si.analysis.flags
			== QScriptAnalysis::LineOrParagraphSeparator),
	};
}

CharAttribute LineShaper::attribute(int position) const {
	Expects(backend().attributes != nullptr);

	const auto &attribute = backend().attributes[position];
	return {
		.graphemeBoundary = bool(attribute.graphemeBoundary),
		.lineBreak = bool(attribute.lineBreak),
		.whiteSpace = bool(attribute.whiteSpace),
	};
}

gsl::span<const int> LineShaper::visualOrder() const {
	if (const auto cached = backend().cached.get()) {
		return cached->visualOrder;
	}
	return backend().visualOrder;
}

int LineShaper::findItem(int position) const {
	auto &backend = const_cast<Backend&>(this->backend());
	if (const auto line = backend.lookup()) {
		if (position < 0 || position >= backend.text.size()) {
			return -1;
		}
		const auto &list = line->positions;
		return int(ranges::upper_bound(list, position) - begin(list)) - 1;
	}
	return backend.wrapped().findItem(position);
}

void LineShaper::shapeRange(
		int firstItem,
		int lastItem,
		bool withAttributes) {
	auto &backend = this->backend();
	const auto count = lastItem - firstItem + 1;
	backend.first = firstItem;
	backend.count = count;
	if (backend.cached) {
		if (!withAttributes
			&& backend.cached->first == firstItem
			&& backend.cached->parts.size() == count) {
			return;
		}
		backend.cached = nullptr;
	}
	auto &e = backend.wrapped();
	backend.fontEngines.resize(count);
	backend.blockIndices.resize(count);
	if (withAttributes) {
		// Before shaping: asked for after it, they take the room twice
		e.attributes();
	}

	auto levels = QVarLengthArray<uchar>(count);
	auto skipIndex = -1;
	for (auto i = 0; i != count; ++i) {
		const auto blockIt = backend.engine().shapeGetBlock(firstItem + i);
		auto &si = e.layoutData->items[firstItem + i];
		backend.blockIndices[i] = backend.engine().blockIndex(si.position);
		if ((*blockIt)->type() == TextBlockType::Skip) {
			// A skip is laid out as if it had no direction of its own, so
			// that it stays at the end of the line it trails.
			levels[i] = si.analysis.bidiLevel = 0;
			skipIndex = i;
		} else {
			levels[i] = si.analysis.bidiLevel;
		}
		if (si.analysis.flags < QScriptAnalysis::TabOrObject) {
			// Taken now, while shaping this item has left its block's font
			// on the engine: after the loop only the last one of them is.
			backend.fontEngines[i] = e.fontEngine(si);
		}
	}
	if (withAttributes) {
		backend.attributes = e.attributes();
	}

	auto &visualOrder = backend.visualOrder;
	visualOrder.resize(count);
	QTextEngine::bidiReorder(count, levels.data(), visualOrder.data());
	if (style::RightToLeft() && skipIndex == count - 1) {
		for (auto i = count; i > 1;) {
			--i;
			visualOrder[i] = visualOrder[i - 1];
		}
		visualOrder[0] = skipIndex;
	}
	if (backend.lookedUp && !withAttributes && !backend.key.isEmpty()) {
		backend.remember();
	}
}

ShapedItem LineShaper::shape(int index) {
	static_assert(sizeof(ItemView) <= sizeof(ShapedItem::_view));
	static_assert(alignof(ItemView) <= alignof(std::max_align_t));
	static_assert(std::is_trivially_copyable_v<ItemView>);
	const auto view = backend().view(index);
	return ShapedItem(
		this,
		index,
		view.length,
		(view.si->analysis.bidiLevel % 2) != 0,
		bytes::object_as_span(&view));
}

int LineShaper::blockIndex(int position) const {
	return const_cast<Backend&>(backend()).engine().blockIndex(position);
}

QString FontPath(const QString &path) {
	return path;
}

} // namespace Ui::Text

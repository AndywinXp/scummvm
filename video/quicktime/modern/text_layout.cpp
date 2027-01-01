/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "video/quicktime/modern/text_layout.h"

#include "common/ptr.h"
#include "common/util.h"
#include "graphics/fontman.h"

#include "video/quicktime/modern/codec_formats.h"
#include "video/quicktime/modern/transfer.h"

namespace QuickTimeModern {

namespace {

bool isLineBreak(Common::u32char_type_t c) {
	return c == '\r' || c == '\n' || c == 0x2028 || c == 0x2029;
}

bool isSpace(Common::u32char_type_t c) {
	return c == ' ' || c == '\t';
}

// Whether a name is the name of a font with characters of one width
bool isFixedName(const Common::String &name) {
	Common::String lower = name;
	lower.toLowercase();
	return lower.contains("mono") || lower.contains("courier") || lower.contains("fixed") || lower.contains("consolas");
}

int ascentOf(const Graphics::Font *font) {
	const int ascent = font->getFontAscent();
	return ascent >= 0 ? ascent : font->getFontHeight() * 3 / 4;
}

} // End of anonymous namespace

const Graphics::Font *DefaultTextFontSource::font(const TextFontRequest &request) const {
	// The Macintosh fonts that have characters of one width: Monaco and Courier
	const bool fixed = request.fontId == 4 || request.fontId == 22 || isFixedName(request.name);
	const bool bold = (request.face & kFaceBold) != 0;

	const Graphics::Font *font = nullptr;
	if (fixed || request.size <= 9)
		font = FontMan.getFontByUsage(Graphics::FontManager::kConsoleFont);
	else if (bold)
		font = FontMan.getFontByUsage(Graphics::FontManager::kBigGUIFont);
	else
		font = FontMan.getFontByUsage(Graphics::FontManager::kGUIFont);

	if (!font)
		font = FontMan.getFontByUsage(Graphics::FontManager::kGUIFont);

	if (!font)
		font = FontMan.getFontByUsage(Graphics::FontManager::kConsoleFont);

	return font;
}

uint32 TextPixels::pixel(const TextColor &color) const {
	return pixel((byte)(color.red >> 8), (byte)(color.green >> 8), (byte)(color.blue >> 8));
}

uint32 TextPixels::invert(uint32 pixel) const {
	uint8 red, green, blue;
	if (_format.bytesPerPixel == 1 && _palette && pixel < _paletteSize) {
		red = _palette[pixel * 3];
		green = _palette[pixel * 3 + 1];
		blue = _palette[pixel * 3 + 2];
	} else {
		_format.colorToRGB(pixel, red, green, blue);
	}

	return this->pixel(255 - red, 255 - green, 255 - blue);
}

uint32 TextPixels::pixel(byte red, byte green, byte blue) const {
	// QuickDraw cuts the colours to five bits and widens the green of a 5-6-5 word: with a clear low bit from 4.1.2 on, by repeating it before
	if (_format.bytesPerPixel == 2 && _format.gBits() == 6) {
		const uint32 word = rgb555Truncated(red, green, blue);
		return _version >= QuickTime::kVersion4_12 ? ((word & 0x7FE0) << 1) | (word & 0x1F) : rgb565From555(word);
	}

	if (_format.bytesPerPixel != 1 || !_palette || _paletteSize == 0)
		return _format.RGBToColor(red, green, blue);

	// The entry nearest to the colour, the first of those that are equally near
	uint best = 0;
	uint bestDistance = 0xFFFFFFFFu;
	for (uint i = 0; i < _paletteSize; i++) {
		const int dr = (int)_palette[i * 3] - red;
		const int dg = (int)_palette[i * 3 + 1] - green;
		const int db = (int)_palette[i * 3 + 2] - blue;
		const uint distance = (uint)(dr * dr + dg * dg + db * db);
		if (distance < bestDistance) {
			bestDistance = distance;
			best = i;
		}
	}

	return best;
}

TextLayout::TextLayout() : _height(0), _widest(0), _wrapWidth(0), _alignment(0) {
}

uint TextLayout::styleAt(uint32 offset) const {
	uint style = 0;
	for (uint i = 1; i < _styles.size(); i++) {
		if ((int32)offset >= _styles[i].startChar)
			style = i;
		else
			break;
	}

	return style;
}

int TextLayout::measure(uint32 start, uint32 end) const {
	int width = 0;
	for (uint32 i = start; i < end && i < _advance.size(); i++)
		width += _advance[i];

	return width;
}

void TextLayout::addLine(uint32 start, uint32 end) {
	TextLine line;
	line.start = start;
	line.end = end;
	line.top = _height;

	// The characters that show: the spaces at the end of a line do not count
	uint32 shown = end;
	while (shown > start && isSpace(_text[shown - 1]))
		shown--;

	line.width = measure(start, shown);
	line.height = 0;
	line.ascent = 0;

	// A line is as high as the highest font on it, and the font of the character that starts an
	// empty one
	const uint32 last = end > start ? end : start;
	for (uint32 i = start; i < last || i == start; i++) {
		const Graphics::Font *font = _fonts[styleAt(i)];
		line.height = MAX(line.height, font->getFontHeight());
		line.ascent = MAX(line.ascent, ascentOf(font));
		if (i + 1 >= last)
			break;
	}

	line.left = 0;
	if (_wrapWidth > 0) {
		if (_alignment == kTextJustifyCenter)
			line.left = (_wrapWidth - line.width) / 2;
		else if (_alignment == kTextJustifyRight)
			line.left = _wrapWidth - line.width;
	}

	_height += line.height;
	_widest = MAX(_widest, line.width);
	_lines.push_back(line);
}

void TextLayout::wrapParagraph(uint32 start, uint32 end) {
	if (start == end) {
		addLine(start, end);
		return;
	}

	uint32 lineStart = start;
	int lineWidth = 0;
	uint32 i = start;
	while (i < end) {
		// A word and the spaces after it
		uint32 wordEnd = i;
		while (wordEnd < end && !isSpace(_text[wordEnd]))
			wordEnd++;

		uint32 next = wordEnd;
		while (next < end && isSpace(_text[next]))
			next++;

		const int wordWidth = measure(i, wordEnd);
		const int spaceWidth = measure(wordEnd, next);

		// The line ends before a word that does not fit; the spaces stay with the line
		if (_wrapWidth > 0 && lineWidth + wordWidth > _wrapWidth && i > lineStart) {
			addLine(lineStart, i);
			lineStart = i;
			lineWidth = 0;
		}

		if (_wrapWidth > 0 && wordWidth > _wrapWidth) {
			// A word that is wider than the box is cut where the box ends
			for (uint32 c = i; c < wordEnd; c++) {
				if (lineWidth + _advance[c] > _wrapWidth && c > lineStart) {
					addLine(lineStart, c);
					lineStart = c;
					lineWidth = 0;
				}

				lineWidth += _advance[c];
			}

			lineWidth += spaceWidth;
		} else {
			lineWidth += wordWidth + spaceWidth;
		}

		i = next;
	}

	addLine(lineStart, end);
}

void TextLayout::layout(const TextFontSource &fonts, const Common::U32String &text, const Common::Array<TextStyle> &styles,
		const Common::Array<TextSample::FontName> &names, int wrapWidth, int alignment) {
	_text = text;
	_styles = styles;
	_lines.clear();
	_fonts.clear();
	_advance.clear();
	_height = 0;
	_widest = 0;
	_wrapWidth = wrapWidth;
	_alignment = alignment;

	if (_styles.empty()) {
		_styles.push_back(TextStyle());
		_styles[0].size = 12;
	}

	for (uint i = 1; i < _styles.size(); i++) {
		for (uint j = i; j > 0 && _styles[j - 1].startChar > _styles[j].startChar; j--)
			SWAP(_styles[j - 1], _styles[j]);
	}

	for (uint i = 0; i < _styles.size(); i++) {
		TextFontRequest request;
		request.fontId = _styles[i].font;
		request.size = _styles[i].size;
		request.face = _styles[i].face;
		for (uint n = 0; n < names.size(); n++) {
			if (names[n].id == request.fontId)
				request.name = names[n].name;
		}

		_fonts.push_back(fonts.font(request));
	}

	for (uint32 i = 0; i < _text.size(); i++)
		_advance.push_back(isLineBreak(_text[i]) ? 0 : _fonts[styleAt(i)]->getCharWidth(_text[i]));

	// The paragraphs: a line break ends one, and a text that ends with one has an empty line after
	// it
	uint32 start = 0;
	const uint32 length = _text.size();
	for (;;) {
		uint32 end = start;
		while (end < length && !isLineBreak(_text[end]))
			end++;

		wrapParagraph(start, end);
		if (end >= length)
			break;

		start = end + 1;
		if (_text[end] == '\r' && start < length && _text[start] == '\n')
			start++;

		if (start >= length) {
			addLine(length, length);
			break;
		}
	}
}

uint TextLayout::lineOf(uint32 offset) const {
	uint found = 0;
	for (uint i = 0; i < _lines.size(); i++) {
		if (_lines[i].start <= offset)
			found = i;
	}

	return found;
}

int TextLayout::advanceTo(const TextLine &line, uint32 offset) const {
	return line.left + measure(line.start, MIN(offset, line.end));
}

Common::Point TextLayout::pointOf(uint32 offset) const {
	if (_lines.empty())
		return Common::Point(0, 0);

	const TextLine &line = _lines[lineOf(MIN<uint32>(offset, _text.size()))];
	return Common::Point(advanceTo(line, offset), line.top + line.height);
}

uint32 TextLayout::offsetAt(const Common::Point &point) const {
	if (_lines.empty())
		return 0;

	// The line is the last one that starts above the place; a place above the text is on the first line
	uint index = 0;
	for (uint i = 0; i < _lines.size(); i++) {
		if (_lines[i].top <= point.y)
			index = i;
	}

	const TextLine &line = _lines[index];
	int edge = line.left;
	uint32 offset = line.start;
	for (uint32 i = line.start; i < line.end && i < _advance.size(); i++) {
		if (point.x < edge + _advance[i] / 2)
			break;

		edge += _advance[i];
		offset = i + 1;
	}

	return offset;
}

void TextLayout::rangeRects(uint32 start, uint32 end, Common::Array<Common::Rect> &rects) const {
	rects.clear();
	if (start >= end)
		return;

	for (uint i = 0; i < _lines.size(); i++) {
		const TextLine &line = _lines[i];
		const uint32 from = MAX(start, line.start);
		const uint32 to = MIN(end, line.end);
		if (from >= to)
			continue;

		rects.push_back(Common::Rect(advanceTo(line, from), line.top, advanceTo(line, to), line.top + line.height));
	}
}

void TextLayout::splitIntoPieces(const TextLine &line, const TextPaint &paint, Common::Array<Piece> &pieces) const {
	pieces.clear();
	uint32 start = line.start;
	while (start < line.end) {
		const uint style = styleAt(start);
		const bool recolored = paint.colorRange && start >= paint.colorStart && start < paint.colorEnd;
		uint32 end = start + 1;
		while (end < line.end && styleAt(end) == style && (paint.colorRange && end >= paint.colorStart && end < paint.colorEnd) == recolored)
			end++;

		Piece piece;
		piece.start = start;
		piece.end = end;
		piece.style = style;
		piece.recolored = recolored;
		pieces.push_back(piece);
		start = end;
	}
}

void TextLayout::paint(const TextPaint &paint) const {
	if (!paint.image || !paint.pixels || paint.clip.isEmpty())
		return;

	Graphics::ManagedSurface image(*paint.image, paint.clip);
	Common::ScopedPtr<Graphics::ManagedSurface> mask;
	if (paint.mask)
		mask.reset(new Graphics::ManagedSurface(*paint.mask, paint.clip));

	const int originX = paint.originX - paint.clip.left;
	const int originY = paint.originY - paint.clip.top;

	Common::Array<Piece> pieces;
	for (uint i = 0; i < _lines.size(); i++) {
		const TextLine &line = _lines[i];
		splitIntoPieces(line, paint, pieces);

		int x = originX + line.left;
		const int baseline = originY + line.top + line.ascent;
		for (uint p = 0; p < pieces.size(); p++) {
			const Piece &piece = pieces[p];
			const Graphics::Font *font = _fonts[piece.style];
			const TextStyle &style = _styles[piece.style];
			const int width = measure(piece.start, piece.end);
			const int y = baseline - ascentOf(font);
			const Common::U32String run(_text.c_str() + piece.start, piece.end - piece.start);

			const TextColor &wanted = paint.overrideColor ? paint.color : (piece.recolored ? paint.rangeColor : style.color);
			const uint32 color = paint.pixels->pixel(wanted);
			font->drawString(&image, run, x, y, width + 16, color, Graphics::kTextAlignLeft);
			if (mask)
				font->drawString(mask.get(), run, x, y, width + 16, 255, Graphics::kTextAlignLeft);

			if (style.face & kFaceUnderline) {
				image.hLine(x, baseline + 1, x + width - 1, color);
				if (mask)
					mask->hLine(x, baseline + 1, x + width - 1, 255);
			}

			x += width;
		}
	}
}

void TextLayout::paintRange(const TextPaint &paint, uint32 start, uint32 end, const TextColor &color, bool invert) const {
	if (!paint.image || !paint.pixels)
		return;

	Common::Array<Common::Rect> rects;
	rangeRects(start, end, rects);
	const uint32 fill = paint.pixels->pixel(color);
	const Graphics::PixelFormat &format = paint.image->format;
	for (uint i = 0; i < rects.size(); i++) {
		Common::Rect rect = rects[i];
		rect.left -= 1;
		rect.right += 1;
		rect.translate(paint.originX, paint.originY);
		rect.clip(paint.clip);
		if (rect.isEmpty())
			continue;

		if (!invert) {
			QuickTimeModern::fillRect(TransferTarget(*paint.image->surfacePtr()), rect, fill);
			if (paint.mask)
				paint.mask->fillRect(rect, 255);

			continue;
		}

		for (int y = rect.top; y < rect.bottom; y++) {
			for (int x = rect.left; x < rect.right; x++) {
				void *where = paint.image->getBasePtr(x, y);
				if (format.bytesPerPixel == 1)
					*(byte *)where = (byte)paint.pixels->invert(*(byte *)where);
				else if (format.bytesPerPixel == 4)
					*(uint32 *)where = paint.pixels->invert(*(uint32 *)where);
				else
					*(uint16 *)where = (uint16)paint.pixels->invert(*(uint16 *)where);
			}
		}
	}
}

namespace {

uint32 readPixel(const Graphics::ManagedSurface &image, int x, int y) {
	const void *where = image.getBasePtr(x, y);
	if (image.format.bytesPerPixel == 1)
		return *(const byte *)where;

	return image.format.bytesPerPixel == 4 ? *(const uint32 *)where : *(const uint16 *)where;
}

void writePixel(Graphics::ManagedSurface &image, int x, int y, uint32 value) {
	void *where = image.getBasePtr(x, y);
	if (image.format.bytesPerPixel == 1)
		*(byte *)where = (byte)value;
	else if (image.format.bytesPerPixel == 4)
		*(uint32 *)where = value;
	else
		*(uint16 *)where = (uint16)value;
}

// The rectangles, cut to the clip, and the smallest rectangle that holds them all
Common::Rect cutRects(const Common::Array<Common::Rect> &rects, const Common::Rect &clip, Common::Array<Common::Rect> &cut) {
	Common::Rect bounds;
	for (uint i = 0; i < rects.size(); i++) {
		Common::Rect rect = rects[i];
		rect.clip(clip);
		if (rect.isEmpty())
			continue;

		if (cut.empty())
			bounds = rect;
		else
			bounds.extend(rect);

		cut.push_back(rect);
	}

	return bounds;
}

bool insideAny(const Common::Array<Common::Rect> &rects, int x, int y) {
	for (uint i = 0; i < rects.size(); i++) {
		if (rects[i].contains(x, y))
			return true;
	}

	return false;
}

} // End of anonymous namespace

void hiliteRects(Graphics::ManagedSurface &image, const Common::Array<Common::Rect> &rects, const Common::Rect &clip, uint32 background, uint32 highlight) {
	Common::Array<Common::Rect> cut;
	const Common::Rect bounds = cutRects(rects, clip, cut);
	for (int y = bounds.top; y < bounds.bottom; y++) {
		for (int x = bounds.left; x < bounds.right; x++) {
			if (!insideAny(cut, x, y))
				continue;

			const uint32 pixel = readPixel(image, x, y);
			if (pixel == background)
				writePixel(image, x, y, highlight);
			else if (pixel == highlight)
				writePixel(image, x, y, background);
		}
	}
}

void invertRects(Graphics::ManagedSurface &image, const Common::Array<Common::Rect> &rects, const Common::Rect &clip, const TextPixels &pixels) {
	Common::Array<Common::Rect> cut;
	const Common::Rect bounds = cutRects(rects, clip, cut);
	for (int y = bounds.top; y < bounds.bottom; y++) {
		for (int x = bounds.left; x < bounds.right; x++) {
			if (insideAny(cut, x, y))
				writePixel(image, x, y, pixels.invert(readPixel(image, x, y)));
		}
	}
}

} // End of namespace QuickTimeModern

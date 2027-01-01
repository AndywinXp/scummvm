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

#ifndef VIDEO_QUICKTIME_MODERN_TEXT_LAYOUT_H
#define VIDEO_QUICKTIME_MODERN_TEXT_LAYOUT_H

#include "common/array.h"
#include "common/rect.h"
#include "common/ustr.h"
#include "graphics/font.h"
#include "graphics/managed_surface.h"
#include "graphics/pixelformat.h"

#include "video/quicktime/modern/text_sample.h"

namespace QuickTimeModern {

struct TextFontRequest {
	int16 fontId;            // The number of a Macintosh font.
	Common::String name;     // Its name when the sample or the description gives one.
	int16 size;              // In points.
	uint8 face;              // TextFace bits.

	TextFontRequest() : fontId(0), size(12), face(0) {}
};

/**
 * Where the fonts of the text come from.
 *
 * The text of a movie is laid out and drawn with the fonts of ScummVM, not
 * with the metrics of the computer that made the movie: a host can offer the
 * fonts that suit it (a TrueType font, a font of the Macintosh) by giving the
 * handler a source of its own.
 */
class TextFontSource {
public:
	virtual ~TextFontSource() {}

	/**
	 * The font for a request. The source owns it and keeps it for as long as the
	 * source lives; it never answers 0.
	 */
	virtual const Graphics::Font *font(const TextFontRequest &request) const = 0;

	/**
	 * Whether the source has a font of that name. A sample names the fonts to try in its
	 * description; a source that cannot tell takes every name.
	 */
	virtual bool hasFont(const Common::String &name) const { return true; }
};

/**
 * The fonts that every ScummVM has: a small fixed one, the font of the
 * interface and its bold one.
 */
class DefaultTextFontSource : public TextFontSource {
public:
	const Graphics::Font *font(const TextFontRequest &request) const override;
};

/**
 * The pixel of a colour on a surface: the colour of the format at the depths
 * with colours, the nearest entry of the palette at the others.
 */
class TextPixels {
public:
	/**
	 * @param format       The pixel format of the surface; CLUT8 for an indexed one.
	 * @param palette      The red, green and blue bytes of its colours, 0 for a surface that has no
	 *                     palette.
	 * @param paletteSize  The number of colours.
	 * @param version      The release; it decides how the green of a 5-6-5 word is widened.
	 */
	TextPixels(const Graphics::PixelFormat &format, const byte *palette, uint paletteSize, QuickTime::Version version = QuickTime::kVersion3_0) : _format(format), _palette(palette),
		_paletteSize(paletteSize), _version(version) {}

	uint32 pixel(const TextColor &color) const;
	uint32 pixel(byte red, byte green, byte blue) const;

	/** The pixel of the colour that is opposite to the colour of a pixel. */
	uint32 invert(uint32 pixel) const;

	const Graphics::PixelFormat &format() const { return _format; }

private:
	Graphics::PixelFormat _format;
	const byte *_palette;
	uint _paletteSize;
	QuickTime::Version _version;
};

struct TextLine {
	uint32 start;    // The first character.
	uint32 end;      // One past the last character of the line, the characters that start a new line left out.
	int width;       // Of the characters that show: the spaces at the end are not counted.
	int height;
	int ascent;
	int top;         // The distance from the top of the text to the top of the line.
	int left;        // The distance from the left of the box to the first character, which the justification decides.
};

struct TextPaint {
	Graphics::ManagedSurface *image;        // Receives the characters in their colours.
	Graphics::ManagedSurface *mask;         // When not 0 it receives 255 where a character is drawn; a surface of one byte per pixel.
	const TextPixels *pixels;
	Common::Rect clip;                      // Nothing is drawn outside it.
	int originX;                            // Where the top left of the text is on the surfaces.
	int originY;
	bool overrideColor;                     // Every character takes the colour below instead of its own.
	TextColor color;
	bool colorRange;                        // The characters from colorStart up to colorEnd take the colour rangeColor instead of their own.
	uint32 colorStart;
	uint32 colorEnd;
	TextColor rangeColor;

	TextPaint() : image(nullptr), mask(nullptr), pixels(nullptr), originX(0), originY(0), overrideColor(false), colorRange(false), colorStart(0),
			colorEnd(0) {}
};

/**
 * Text broken into lines and put in a box, with the fonts of a source.
 *
 * The lines end at the characters that start a new line and where a word
 * would pass the width of the box; a word wider than the box is cut. Lines are
 * as high as the highest font of the characters on them, and the text as high
 * as the lines. Every number is in pixels of the box. A text that ends with a
 * line break has an empty line at the end, as the editor of the original has.
 */
class TextLayout {
public:
	TextLayout();

	/**
	 * Lay out a text.
	 *
	 * @param styles     The runs of style, by their first character; the first run applies to the
	 *                   start of the text.
	 * @param names      The names of the fonts by number.
	 * @param wrapWidth  The width of the box; 0 for lines that never wrap.
	 * @param alignment  A TextJustification.
	 */
	void layout(const TextFontSource &fonts, const Common::U32String &text, const Common::Array<TextStyle> &styles,
			const Common::Array<TextSample::FontName> &names, int wrapWidth, int alignment);

	uint lineCount() const { return _lines.size(); }
	const TextLine &line(uint index) const { return _lines[index]; }

	/** The height of all the lines. */
	int height() const { return _height; }

	int widestLine() const { return _widest; }

	uint32 length() const { return _text.size(); }

	uint lineOf(uint32 offset) const;

	/**
	 * The left edge of the character at an offset of a given line, from the left of the box; an offset
	 * that the line does not hold is the end of the line.
	 */
	int edgeOn(uint line, uint32 offset) const { return advanceTo(_lines[line], offset); }

	/**
	 * The place of a character: the left edge of it and the bottom of its line,
	 * from the top left of the text. A character past the end is at the end of
	 * the text.
	 */
	Common::Point pointOf(uint32 offset) const;

	/**
	 * The character edge that is nearest to a place of the text, from its top left: the offset
	 * that a click there puts the caret at.
	 */
	uint32 offsetAt(const Common::Point &point) const;

	/**
	 * The rectangles that a range of characters covers, one for each line it
	 * touches, from the top left of the text.
	 */
	void rangeRects(uint32 start, uint32 end, Common::Array<Common::Rect> &rects) const;

	void paint(const TextPaint &paint) const;

	void paintRange(const TextPaint &paint, uint32 start, uint32 end, const TextColor &color, bool invert) const;

private:
	struct Piece {
		uint32 start;
		uint32 end;
		uint style;
		bool recolored;   // The characters of the piece take the colour of the range of the paint.
	};

	Common::U32String _text;
	Common::Array<TextStyle> _styles;
	Common::Array<const Graphics::Font *> _fonts;
	Common::Array<int> _advance;
	Common::Array<TextLine> _lines;
	int _height;
	int _widest;
	int _wrapWidth;
	int _alignment;

	uint styleAt(uint32 offset) const;
	int measure(uint32 start, uint32 end) const;
	void addLine(uint32 start, uint32 end);
	void wrapParagraph(uint32 start, uint32 end);
	void splitIntoPieces(const TextLine &line, const TextPaint &paint, Common::Array<Piece> &pieces) const;
	int advanceTo(const TextLine &line, uint32 offset) const;
};

/**
 * Draw over the pixels of rectangles the way QuickDraw does, each pixel of the union of the rectangles once.
 * The hilite mode swaps two colours: the pixels that are the background take the highlight and the pixels that are
 * the highlight take the background; all the others stay. Inverting takes the opposite colour of every pixel.
 *
 * @param clip  Nothing outside it changes.
 */
void hiliteRects(Graphics::ManagedSurface &image, const Common::Array<Common::Rect> &rects, const Common::Rect &clip, uint32 background, uint32 highlight);
void invertRects(Graphics::ManagedSurface &image, const Common::Array<Common::Rect> &rects, const Common::Rect &clip, const TextPixels &pixels);

} // End of namespace QuickTimeModern

#endif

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

#ifndef VIDEO_QUICKTIME_MODERN_SHAPE_SPAN8_H
#define VIDEO_QUICKTIME_MODERN_SHAPE_SPAN8_H

#include "common/scummsys.h"

#include "graphics/surface.h"

#include "video/quicktime/modern/shape_raster.h"

namespace QuickTimeModern {

class CurveGradient;
class IndexedDevice;

/**
 * Draws the spans of a shape into pixels of 8 bits, which are entries of the colour table of the
 * display, as the original does: by words of four pixels, where only the first pixel of the
 * span and the first one after it fade in and out, by the part of them that the shape covers
 * whatever the slope of the edge.
 *
 * A pixel that fades is the entry that the lookup of the display gives for the mix of the two
 * colours; the entries of the table have 16 bit channels.
 */
class Span8Writer {
public:
	/**
	 * @param surface  The picture, one byte to a pixel.
	 * @param device   The colour table of the display and its lookup.
	 * @param origin   The column of the surface that the first pixel of the picture is in: the words
	 *                 are counted from the left of the surface, which the picture may be a part of.
	 * @param allReversed  Whether the colours of the gradient go from right to left in every word
	 *                 of the span (3.0), not only the ones after the first (4.1.2).
	 */
	Span8Writer(Graphics::Surface &surface, const IndexedDevice &device, int32 origin, bool allReversed);

	/**
	 * The ramp that the colours of the pixels come from; none for the colour of the shape. Each
	 * pixel of the ramp is looked up in the display, which gives the entries of a block of two
	 * pixels by two rows for it; the pixel takes the one of its place in the block.
	 */
	void setGradient(CurveGradient *gradient) { _gradient = gradient; }

	/**
	 * The row of the display that the first row of the picture is in; the block of the lookup that
	 * a pixel takes its entry from goes by the parity of the row of the display.
	 */
	void setRowOrigin(int32 row) { _rowOrigin = row; }

	/**
	 * Draw a row of a span.
	 *
	 * @param span       Where it is.
	 * @param color      The entry of the colour table that the shape has.
	 * @param antialias  Whether the pixels at the border fade.
	 */
	void draw(const SpanRow &span, byte color, bool antialias);

	/**
	 * The entry that the lookup gives for a pixel mixed with a colour by a part
	 * (16.16) of the colour.
	 */
	byte blend(byte destination, byte color, int32 alpha) const;

	/**
	 * The pixel of a column and row; the rows follow one another in memory, so
	 * a column past the end is in the next row.
	 */
	uint32 read(int32 x, int32 y) const;
	void write(int32 x, int32 y, uint32 value);

private:
	Graphics::Surface &_surface;
	const IndexedDevice &_device;
	int32 _origin;
	bool _allReversed;
	CurveGradient *_gradient;
	int32 _wordOfColors;
	int32 _row;
	int32 _rowOrigin;
	bool _reversed;
	byte _colors[4];
	byte _inOrder[4];

	bool place(int32 &x, int32 &y) const;
	void fadeWord(int32 word, int32 row, uint32 mask, int32 coverage);
	void colorsOfWord(int32 word, byte color);
	void fetchColors(byte color);
};

} // End of namespace QuickTimeModern

#endif

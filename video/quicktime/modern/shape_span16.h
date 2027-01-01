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

#ifndef VIDEO_QUICKTIME_MODERN_SHAPE_SPAN16_H
#define VIDEO_QUICKTIME_MODERN_SHAPE_SPAN16_H

#include "common/scummsys.h"

#include "graphics/surface.h"

#include "video/quicktime/modern/shape_raster.h"

namespace QuickTimeModern {

class CurveGradient;
class CurveTransfer;

/**
 * Draws the spans of a shape into pixels of 16 bits, as the original does: two pixels at a time,
 * in numbers that hold a pair, the first pixel of the pair in the high half.
 *
 * The colour of a shape is a pair of pixels of 5 bits for each component, and so are the
 * colours of a gradient. A picture of 5-6-5 pixels is made in the same pairs after the green
 * of each pixel has lost its last bit, and has it back when the pair is written.
 *
 * The pixels that fade at the border are found from the pairs too, and the pixel that a span
 * fades in on the left is not always the one that the numbers of the span name: the original
 * counts the pixels from the word of the span, which puts the fade of a span that starts at
 * an even pixel one word too far to the right when the count is odd. That shows in the picture
 * and is kept.
 */
class Span16Writer {
public:
	/**
	 * @param surface  The picture, 16 bit pixels.
	 * @param is565    Whether the green has six bits.
	 * @param origin   The column of the surface that the first pixel of the picture is in: the pairs
	 *                 are counted from the left of the surface, which the picture may be a part of.
	 */
	Span16Writer(Graphics::Surface &surface, bool is565, int32 origin);

	/**
	 * The mode that the pixels are combined with the colour by; none for the
	 * colour as it is.
	 */
	void setTransfer(const CurveTransfer *transfer) { _transfer = transfer; }

	/**
	 * The ramp that the colours of the pixels come from; none for the colour of
	 * the shape.
	 */
	void setGradient(CurveGradient *gradient) { _gradient = gradient; }

	/**
	 * Draw a row of a span.
	 *
	 * @param span       Where it is.
	 * @param pattern    The colour of the shape, a pair of pixels.
	 * @param antialias  Whether the pixels at the border fade.
	 */
	void draw(const SpanRow &span, uint32 pattern, bool antialias);

	/**
	 * The pair of pixels that is made of one colour of 8 bit components with
	 * the alpha in the top byte.
	 */
	static uint32 pairOfColor(uint32 argb);

	/**
	 * The mix of two pixels of a pair by the part of the first that is covered
	 * (16.16).
	 */
	static uint32 blendPair(uint32 destination, uint32 mask, uint32 source, int32 alpha);

	static uint32 load565Pair(uint32 word);
	static uint32 store565Pair(uint32 pair);

private:
	Graphics::Surface &_surface;
	bool _is565;
	const CurveTransfer *_transfer;
	CurveGradient *_gradient;
	int32 _origin;
	int32 _columns;   // the pixels of a row of the surface, the pad pixel of an odd width included

	uint32 pixelValue(uint32 pixel) const;
	uint16 *pixelAt(int32 index) const;
	uint32 load(int32 word) const;
	void store(int32 word, uint32 pair);
	uint32 match(uint32 pair, uint32 colour) const;
	uint32 nextColour();
	void drawPlain(const SpanRow &span, uint32 pattern);
	void drawSoft(const SpanRow &span, uint32 pattern);
};

} // End of namespace QuickTimeModern

#endif

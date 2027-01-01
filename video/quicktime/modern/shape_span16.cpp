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

#include "video/quicktime/modern/shape_span16.h"

#include "video/quicktime/modern/curve_gradient.h"
#include "video/quicktime/modern/curve_transfer.h"
#include "video/quicktime/modern/shape_math.h"

namespace QuickTimeModern {

using namespace ShapeMath;

Span16Writer::Span16Writer(Graphics::Surface &surface, bool is565, int32 origin) : _surface(surface), _is565(is565), _transfer(nullptr),
		_gradient(nullptr), _origin(origin), _columns((surface.pitch / 2 + 1) & ~1) {}

uint32 Span16Writer::pairOfColor(uint32 argb) {
	const uint32 pixel = ((argb >> 16) & 0x8000u) | (((argb >> 19) & 0x1Fu) << 10) | (((argb >> 11) & 0x1Fu) << 5) | ((argb >> 3) & 0x1Fu);
	return (pixel << 16) | pixel;
}

// A pair of 5-6-5 pixels as the pair of 5-5-5 pixels that the arithmetic is made on: the first pixel of the pair moves to the high half
uint32 Span16Writer::load565Pair(uint32 word) {
	return ((word & 0x1Fu) << 16) | ((word & 0xFFC1FFFFu) >> 17) | ((word & 0x1F0000u) >> 16) | ((word & 0xFFC0u) << 15);
}

uint32 Span16Writer::store565Pair(uint32 pair) {
	return ((pair & 0x3Fu) << 16) | ((pair & 0x3F0000u) >> 16) | ((pair & 0x7FE00000u) >> 15) | ((pair & 0xFFFFFFE0u) << 17);
}

// The pixels of the mask are the ones that are mixed. A mask that has the high half takes its pixel from the high halves of both numbers
// and has the low half of the source for the other pixel.
uint32 Span16Writer::blendPair(uint32 destination, uint32 mask, uint32 source, int32 alpha) {
	if (!mask || alpha == 0x10000)
		return source;

	uint32 destinationBits = mask & destination;
	uint32 sourceBits = mask & source;
	if ((mask & 0xFFFF0000u) != 0) {
		destinationBits >>= 16;
		sourceBits >>= 16;
	}

	const int32 weight = (int16)((alpha + 128) >> 8);
	const int32 blue = (int32)(8 * ((uint32)(256 - weight) * (destinationBits & 0x1F) + (uint32)weight * (sourceBits & 0x1F))) / 2048;
	const int32 green = (weight * (int32)((uint16)(sourceBits & 0x3E0) >> 2) + (256 - weight) * (int32)((uint16)(destinationBits & 0x3E0) >> 2)) / 2048;
	const int32 red = ((256 - weight) * (int32)((uint16)(destinationBits & 0x7C00) >> 7) + weight * (int32)((uint16)(sourceBits & 0x7C00) >> 7)) / 2048;
	const uint32 result = (uint32)(blue | (32 * (green | (32 * red))));
	if ((mask & 0xFFFF0000u) != 0)
		return (uint16)source | (result << 16);

	return result;
}

// The pixel at a place of the rows as the original has them: a row is a whole number of pairs, and the one after the last pixel of
// a row is the first of the next. The places are counted from the left of the surface; the pixels of a row of it that are not
// in the picture are reached too.
// The 5-6-5 pairs are made from the pixels as the words of the machine have them, while the picture keeps them with the bytes of each pixel
// the other way round
uint32 Span16Writer::pixelValue(uint32 pixel) const {
	return _is565 ? ((pixel & 0xFFu) << 8) | ((pixel >> 8) & 0xFFu) : pixel & 0xFFFFu;
}

uint16 *Span16Writer::pixelAt(int32 index) const {
	if (index < 0)
		return nullptr;

	const int32 y = index / _columns;
	const int32 x = index % _columns;
	if (y >= _surface.h || x >= _surface.pitch / 2)
		return nullptr;

	return reinterpret_cast<uint16 *>(static_cast<byte *>(_surface.getBasePtr(0, y)) + 2 * (x - _origin));
}

// The pair of the given number, counted from the first pair of the first row
uint32 Span16Writer::load(int32 word) const {
	const uint16 *first = pixelAt(2 * word);
	const uint16 *second = pixelAt(2 * word + 1);
	const uint32 low = first ? pixelValue(*first) : 0;
	const uint32 high = second ? pixelValue(*second) : 0;
	if (_is565)
		return load565Pair((high << 16) | low);

	return (low << 16) | high;
}

void Span16Writer::store(int32 word, uint32 pair) {
	uint32 stored = pair;
	if (_is565)
		stored = store565Pair(pair);
	else
		stored = (pair >> 16) | (pair << 16);

	uint16 *first = pixelAt(2 * word);
	uint16 *second = pixelAt(2 * word + 1);
	if (first)
		*first = (uint16)pixelValue(stored);

	if (second)
		*second = (uint16)pixelValue(stored >> 16);
}

uint32 Span16Writer::match(uint32 pair, uint32 colour) const {
	return _transfer ? _transfer->matchPair(pair, colour) : colour;
}

uint32 Span16Writer::nextColour() {
	return _gradient->nextPair16();
}

void Span16Writer::draw(const SpanRow &span, uint32 pattern, bool antialias) {
	// The columns of the span are the ones of the surface
	SpanRow moved = span;
	moved.start += _origin;
	moved.end += _origin;
	if (_gradient)
		_gradient->beginSpan(span.row, ((moved.start >> 1) * 2) - _origin);

	if (antialias)
		drawSoft(moved, pattern);
	else
		drawPlain(moved, pattern);
}

// The pairs of the span with the colour of the shape, or the colours of the gradient, one number for each pair
void Span16Writer::drawPlain(const SpanRow &span, uint32 pattern) {
	// The pixels of a 5-6-5 span that the colour does not cover are left as they are: the pair that they are in is not made again
	if (_is565 && !_gradient && !_transfer) {
		const uint32 colour = store565Pair(pattern);
		for (int32 x = span.start; x < span.end; x++) {
			uint16 *pixel = pixelAt(span.row * _columns + x);
			if (pixel)
				*pixel = (uint16)pixelValue((x & 1) ? colour >> 16 : colour);
		}

		return;
	}

	const int32 firstWord = span.start >> 1;
	const int32 lastWord = span.end >> 1;
	uint32 leftMask = (span.start & 1) ? 0x0000FFFFu : 0xFFFFFFFFu;
	uint32 rightMask = (span.end & 1) ? 0xFFFF0000u : 0;
	if (lastWord == firstWord) {
		leftMask &= rightMask;
		rightMask = 0;
	}

	int32 middle = lastWord - firstWord - 2;
	int32 word = span.row * (_columns / 2) + firstWord;
	uint32 colour = _gradient ? nextColour() : pattern;
	uint32 value = load(word);
	store(word, (value & ~leftMask) | (leftMask & match(value, colour)));
	++word;

	for (; middle >= 0; --middle) {
		value = load(word);
		colour = _gradient ? nextColour() : pattern;
		store(word, match(value, colour));
		++word;
	}

	if (rightMask) {
		value = load(word);
		colour = _gradient ? nextColour() : pattern;
		store(word, (value & ~rightMask) | (rightMask & match(value, colour)));
	}
}

// The same with the pixels at the border mixed with what is there
void Span16Writer::drawSoft(const SpanRow &span, uint32 pattern) {
	const int32 firstWord = span.start >> 1;
	const int32 lastWord = span.end >> 1;
	uint32 leftMask = (span.start & 1) ? 0x0000FFFFu : 0xFFFFFFFFu;
	uint32 rightMask = (span.end & 1) ? 0xFFFF0000u : 0;
	if (lastWord == firstWord) {
		leftMask &= rightMask;
		rightMask = 0;
	}

	int32 middle = lastWord - firstWord - 2;
	const int32 first = span.row * (_columns / 2) + firstWord;
	const int16 leftPixels = (int16)span.leftPixels;
	int16 pixelsLeft = leftPixels;
	int32 coverage = span.leftCoverage;
	if (leftPixels < 0) {
		pixelsLeft = 0;
		coverage = 0x10000;
	}

	uint32 colour = _gradient ? nextColour() : pattern;
	if (pixelsLeft) {
		const int32 coverageStep = fixedDivide(coverage, (leftPixels + 1) << 16);
		coverage = coverageStep;
		int32 out = first - pixelsLeft / 2;
		uint32 pixelMask;
		if ((leftMask & 0xFFFF0000u) != 0)
			pixelMask = (pixelsLeft & 1) == 0 ? 0xFFFF0000u : 0xFFFFu;
		else
			pixelMask = (pixelsLeft & 1) == 0 ? 0xFFFFu : 0xFFFF0000u;

		do {
			const uint32 logical = load(out);
			const uint32 matched = match(logical, colour);
			const uint32 blended = pixelMask & blendPair(logical, pixelMask, matched, coverage);
			const uint32 keepMask = ~pixelMask;
			pixelMask >>= 16;
			store(out, (logical & keepMask) | blended);
			if (!pixelMask) {
				++out;
				pixelMask = 0xFFFF0000u;
				if (_gradient)
					colour = nextColour();
			}

			coverage += coverageStep;
			--pixelsLeft;
		} while (pixelsLeft);
	}

	int32 word = first;
	{
		const uint32 logical = load(word);
		const uint32 matched = match(logical, colour);
		const uint32 blended = blendPair(logical, leftMask, matched, coverage);
		store(word, (logical & ~leftMask) | (leftMask & blended));
	}

	if (middle >= 0 || (uint16)leftMask)
		++word;

	for (; middle >= 0; --middle) {
		if (_gradient)
			colour = nextColour();

		store(word, match(load(word), colour));
		++word;
	}

	uint32 pixelMask = 0xFFFF0000u;
	if (rightMask) {
		const uint32 logical = load(word);
		const uint32 matched = match(logical, colour);
		pixelMask = 0xFFFFu;
		store(word, (matched & rightMask) | (logical & ~rightMask));
	} else if (_gradient) {
		colour = nextColour();
	}

	int16 pixelsRight = (int16)span.rightPixels;
	if (pixelsRight) {
		int32 fading = span.rightCoverage;
		const int32 fadeStep = fixedDivide(fading, pixelsRight << 16);
		do {
			const uint32 logical = load(word);
			const uint32 matched = match(logical, colour);
			const uint32 blended = pixelMask & blendPair(logical, pixelMask, matched, fading);
			const uint32 keepMask = ~pixelMask;
			pixelMask >>= 16;
			fading -= fadeStep;
			store(word, (logical & keepMask) | blended);
			if (!pixelMask) {
				++word;
				pixelMask = 0xFFFF0000u;
				if (_gradient)
					colour = nextColour();
			}

			--pixelsRight;
		} while (pixelsRight);
	}
}

} // End of namespace QuickTimeModern

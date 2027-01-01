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

#include "video/quicktime/modern/shape_span8.h"

#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/curve_gradient.h"
#include "video/quicktime/modern/indexed.h"

namespace QuickTimeModern {

using namespace QuickTime;

Span8Writer::Span8Writer(Graphics::Surface &surface, const IndexedDevice &device, int32 origin, bool allReversed) : _surface(surface), _device(device),
		_origin(origin), _allReversed(allReversed), _gradient(nullptr), _wordOfColors(-1), _row(0), _rowOrigin(0), _reversed(false) {
	memset(_colors, 0, sizeof(_colors));
	memset(_inOrder, 0, sizeof(_inOrder));
}

// The rows of the original's pictures are a whole number of words: the places after the last pixel of a row are pad, and the next row starts
// after them
bool Span8Writer::place(int32 &x, int32 &y) const {
	const int32 columns = (_surface.w + 3) & ~3;
	if (x >= columns) {
		y += x / columns;
		x %= columns;
	}

	return x >= 0 && x < _surface.w && y >= 0 && y < _surface.h;
}

uint32 Span8Writer::read(int32 x, int32 y) const {
	return place(x, y) ? *static_cast<const byte *>(_surface.getBasePtr(x, y)) : 0;
}

void Span8Writer::write(int32 x, int32 y, uint32 value) {
	if (place(x, y))
		*static_cast<byte *>(_surface.getBasePtr(x, y)) = (byte)value;
}

byte Span8Writer::blend(byte destination, byte color, int32 alpha) const {
	if (alpha == 0x10000)
		return color;

	const int32 weight = (int16)((uint32)(fixMul(16711680, alpha) + 0x8000) >> 16);
	const int32 complement = 255 - weight;
	const byte *from = _device.palette() + destination * 3;
	const byte *to = _device.palette() + color * 3;
	int32 channel[3];
	for (int i = 0; i < 3; i++)
		channel[i] = CLIP<int32>((int32)(((uint32)from[i] * 257 * complement + (uint32)to[i] * 257 * weight) >> 8), 0, 0xFFFF);

	const uint32 entry = _device.ditherLookup()[IndexedDevice::cell((byte)(channel[0] >> 8), (byte)(channel[1] >> 8), (byte)(channel[2] >> 8))];
	return (byte)(entry & 0xFF);
}

// The colours of the pixels of a word, asked once for each word of the span
void Span8Writer::colorsOfWord(int32 word, byte color) {
	if (word == _wordOfColors)
		return;

	_wordOfColors = word;
	fetchColors(color);
}

// The colour of the shape, or the next four of the gradient, which comes in the order that the words are drawn. A pixel of the gradient is a word
// of the lookup of the display, which holds the entries for a block of two pixels by two rows: the pixel takes the one of its place in the block.
// The words after the first of a span take the colours in the order of the pixels from right to left, so the block is the other way round in
// them (in 3.0 the first word as well); the order of the pixels is kept for the end of the span, which takes it from 4.1.2 on.
void Span8Writer::fetchColors(byte color) {
	if (!_gradient) {
		memset(_colors, color, sizeof(_colors));
		memset(_inOrder, color, sizeof(_inOrder));
		return;
	}

	for (int i = 0; i < 4; i++) {
		const uint32 argb = _gradient->nextDithered(0);
		const uint32 packed = _device.ditherLookup()[IndexedDevice::cell((byte)(argb >> 16), (byte)(argb >> 8), (byte)argb)];
		const byte entry = (byte)(packed >> (8 * (2 * (i & 1) + (((_row + _rowOrigin) ^ 1) & 1))));
		_inOrder[i] = entry;
		_colors[_reversed ? 3 - i : i] = entry;
	}
}

// The pixels of a word in the mask take their colours, the first of them faded by the part of it that the shape covers
void Span8Writer::fadeWord(int32 word, int32 row, uint32 mask, int32 coverage) {
	bool first = true;
	for (int p = 0; p < 4; p++) {
		if (!(mask & (1u << p)))
			continue;

		const int32 x = 4 * word + p - _origin;
		const byte color = _colors[p];
		write(x, row, first ? blend((byte)read(x, row), color, coverage) : color);
		first = false;
	}
}

void Span8Writer::draw(const SpanRow &span, byte color, bool antialias) {
	const int32 row = span.row;
	_row = row;
	_reversed = false;
	_wordOfColors = -1;
	if (span.start < 0 || span.end < 0 || (!antialias && !_gradient)) {
		for (int32 x = span.start; x < span.end; x++)
			write(x, row, color);

		return;
	}

	// In 3.0 a gradient without soft edges draws nothing at 8 bits
	if (!antialias && _allReversed)
		return;

	if (!antialias) {
		// Words of four pixels, the colours of the gradient being asked in their order
		const int32 first = span.start + _origin;
		const int32 last = span.end + _origin;
		_gradient->beginSpan(row, 4 * (first >> 2) - _origin);
		for (int32 word = first >> 2; 4 * word < last; word++) {
			colorsOfWord(word, color);
			for (int p = 0; p < 4; p++) {
				const int32 x = 4 * word + p;
				if (x >= first && x < last)
					write(x - _origin, row, _colors[p]);
			}
		}

		return;
	}

	const int32 start = span.start + _origin;
	const int32 end = span.end + _origin;
	const int32 firstWord = start >> 2;
	const int32 lastWord = end >> 2;
	if (_gradient)
		_gradient->beginSpan(row, 4 * firstWord - _origin);

	// The pixels of a word that a part of the span covers, a bit for each, the first pixel being the lowest bit
	uint32 left = (0xFu << (start & 3)) & 0xFu;
	uint32 right = (1u << (end & 3)) - 1;
	if (lastWord == firstWord) {
		left &= right;
		right = 0;
	}

	const int32 middle = lastWord - firstWord - 2;
	int32 word = firstWord;

	_reversed = _allReversed;
	colorsOfWord(word, color);
	fadeWord(word, row, left, span.leftCoverage);
	_reversed = true;
	const bool leftReachesEnd = (left & 8) != 0;
	if (middle >= 0 || leftReachesEnd)
		++word;

	for (int32 count = 0; count <= middle; count++, word++) {
		colorsOfWord(word, color);
		for (int p = 0; p < 4; p++)
			write(4 * word + p - _origin, row, _colors[p]);
	}

	uint32 next;
	_reversed = _allReversed;
	if (right) {
		for (int p = 0; p < 4; p++) {
			if (right & (1u << p))
				write(4 * word + p - _origin, row, _reversed ? _colors[p] : _inOrder[p]);
		}

		next = (right & 4) ? 8 : (right & 2) ? 4 : 2;
	} else if (leftReachesEnd) {
		next = 1;
	} else {
		next = (left << 1) & 0xFu;
	}

	if (span.rightPixels) {
		// the pixel that fades takes the colour of its place in the next word
		fetchColors(color);
		fadeWord(word, row, next, span.rightCoverage);
	}
}

} // End of namespace QuickTimeModern

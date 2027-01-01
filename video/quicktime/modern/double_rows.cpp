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

#include "video/quicktime/modern/double_rows.h"

#include "common/endian.h"
#include "common/util.h"

namespace QuickTimeModern {

namespace {

// The ordered dither of four by four pixels, walked by a counter of pixels.
const byte kDitherPattern[16] = {5, 1, 4, 0, 3, 7, 2, 6, 4, 0, 5, 1, 2, 6, 3, 7};

// The mean of two pixels as the converters take it, on the words of 32 bits as they are: both are
// halved whole, the bit that falls into the next channel is taken off again, and the rounding bit
// comes from the lowest bit of the lowest byte only.
uint32 mean(uint32 first, uint32 second) {
	return (first >> 1) + (second >> 1) + ((byte)first & (byte)second & 1u) - (((first ^ second) >> 1) & 0x808080u);
}

class Doubler {
public:
	Doubler(const Graphics::Surface &source, const Common::Rect &sourceRect, Graphics::Surface &target, const Common::Rect &targetRect) : _source(source),
			_sourceRect(sourceRect), _target(target), _targetRect(targetRect), _width(sourceRect.width()), _height(sourceRect.height()),
			_odd((targetRect.left & 1) != 0), _carries(target.format.gBits() == 5) {
		_shift[0] = channelShift(255, 0, 0);
		_shift[1] = channelShift(0, 255, 0);
		_shift[2] = channelShift(0, 0, 255);
	}

	void drawPlain();
	void drawDithered();

private:
	// The position, in a word that is loaded from the memory of the source pixel by pixel byte by
	// byte, of the lowest bit of a channel.
	int channelShift(byte red, byte green, byte blue) const {
		byte memory[4];
		WRITE_UINT32(memory, _source.format.ARGBToColor(0, red, green, blue));
		const uint32 word = READ_LE_UINT32(memory);
		int shift = 0;

		while (shift < 32 && !((word >> shift) & 1))
			shift++;

		return shift & ~7;
	}

	uint32 word(int x, int y) const { return READ_LE_UINT32(_source.getBasePtr(_sourceRect.left + x, _sourceRect.top + y)); }

	// The pixel of the target for a colour of the source, the channels cut to the bits that the
	// target has.
	uint32 convert(uint32 word, uint dither = 0) const {
		const uint red = MIN<uint>(((word >> _shift[0]) & 0xFF) + dither, 255);
		const uint green = MIN<uint>(((word >> _shift[1]) & 0xFF) + dither, 255);
		const uint blue = MIN<uint>(((word >> _shift[2]) & 0xFF) + dither, 255);
		return _target.format.ARGBToColor(0, (byte)red, (byte)green, (byte)blue);
	}

	// A target of 5-5-5 bits is a big endian one for the converters: the two high bits of the green
	// of a pixel are carried into the pixel that follows.
	uint32 carry(uint32 pixel) const { return _carries ? pixel & (3u << _target.format.gShift << 3) : 0; }

	// The pixel of a row of the target: the row counts from the top of the rectangle, the column
	// from its left side. The converters write a pixel past the right side of the rectangle in the
	// last row; what the target does not hold is left out.
	void store(int row, int column, uint32 value) {
		const int x = _targetRect.left + column, y = _targetRect.top + row;

		if (x >= 0 && x < _target.w && y >= 0 && y < _target.h)
			WRITE_UINT16(_target.getBasePtr(x, y), value);
	}

	const Graphics::Surface &_source;
	Common::Rect _sourceRect;
	Graphics::Surface &_target;
	Common::Rect _targetRect;
	int _width, _height;
	bool _odd;
	bool _carries;
	int _shift[3];
};

void Doubler::drawPlain() {
	uint32 lastAverage = 0;

	for (int y = 0; y < _height; y++) {
		const bool lastRow = y + 1 >= _height;
		const int below = lastRow ? y : y + 1;
		const int top = 2 * y, bottom = 2 * y + 1;
		uint32 pixel = word(0, y);
		uint32 mixed = mean(pixel, word(0, below));

		if (!_odd) {
			for (int x = 1; x <= _width; x++) {
				uint32 nextPixel = pixel, nextMixed = mixed;

				if (x < _width) {
					nextPixel = word(x, y);
					nextMixed = mean(nextPixel, word(x, below));
				}

				const int column = 2 * (x - 1);
				store(top, column, convert(pixel));
				store(top, column + 1, convert(mean(pixel, nextPixel)) | carry(convert(pixel)));
				store(bottom, column, convert(mixed));
				store(bottom, column + 1, convert(mean(mixed, nextMixed)) | carry(convert(mixed)));
				pixel = nextPixel;
				mixed = nextMixed;
			}

			continue;
		}

		// The row starts on the second pixel of a pair: the first pixel goes alone and the pairs
		// that follow are one pixel off the ones above.
		store(top, 0, convert(pixel));
		store(bottom, 0, convert(mixed));

		for (int x = 1; x < _width; x++) {
			const uint32 nextPixel = word(x, y);
			const uint32 nextMixed = mean(nextPixel, word(x, below));
			lastAverage = mean(pixel, nextPixel);
			const uint32 mixedAverage = mean(mixed, nextMixed);

			store(top, 2 * x - 1, convert(lastAverage));
			store(top, 2 * x, convert(nextPixel) | carry(convert(lastAverage)));
			store(bottom, 2 * x - 1, convert(mixedAverage));
			store(bottom, 2 * x, convert(nextMixed) | carry(convert(mixedAverage)));
			pixel = nextPixel;
			mixed = nextMixed;
		}

		const int last = 2 * _width - 1;

		if (!lastRow) {
			store(top, last, convert(pixel));
			store(bottom, last, convert(mixed));
			continue;
		}

		// The last row writes the mean, the last pixel with the carry of the mean, and the last
		// pixel again: two pixels past the width of the rectangle.
		const uint32 pair = convert(lastAverage);
		const uint32 end = convert(pixel);

		for (int row = top; row <= bottom; row++) {
			store(row, last, pair);
			store(row, last + 1, end | carry(pair));
			store(row, last + 2, end);
		}
	}
}

void Doubler::drawDithered() {
	uint counter = 0, dither = 0;
	uint32 lastAverage = 0;

	// Every row but the last takes the mean with the row below; the counter of the pattern goes on
	// by the width and then by the value that it points at.
	for (int y = 0; y + 1 < _height; y++) {
		const int top = 2 * y, bottom = 2 * y + 1;
		uint32 pixel = word(0, y);
		uint32 mixed = mean(pixel, word(0, y + 1));

		if (!_odd) {
			for (int x = 0; x + 1 < _width; x++) {
				const uint32 nextPixel = word(x + 1, y);
				const uint32 nextMixed = mean(nextPixel, word(x + 1, y + 1));
				dither = kDitherPattern[(counter + x) & 15];

				store(top, 2 * x, convert(pixel, dither));
				store(top, 2 * x + 1, convert(mean(pixel, nextPixel), dither));
				store(bottom, 2 * x, convert(mixed, dither));
				store(bottom, 2 * x + 1, convert(mean(mixed, nextMixed), dither));
				pixel = nextPixel;
				mixed = nextMixed;
			}

			// the last column is the pixel twice
			dither = kDitherPattern[(counter + _width - 1) & 15];
			store(top, 2 * (_width - 1), convert(pixel, dither));
			store(top, 2 * (_width - 1) + 1, convert(pixel, dither));
			store(bottom, 2 * (_width - 1), convert(mixed, dither));
			store(bottom, 2 * (_width - 1) + 1, convert(mixed, dither));
		} else {
			dither = kDitherPattern[counter & 15];
			store(top, 0, convert(pixel, dither));
			store(bottom, 0, convert(mixed, dither));

			for (int x = 1; x < _width; x++) {
				const uint32 nextPixel = word(x, y);
				const uint32 nextMixed = mean(nextPixel, word(x, y + 1));
				const uint32 average = mean(pixel, nextPixel);
				const uint32 mixedAverage = mean(mixed, nextMixed);
				dither = kDitherPattern[(counter + x) & 15];

				// the bottom row gets the mean of its two pixels in both of them
				store(top, 2 * x - 1, convert(average, dither));
				store(top, 2 * x, convert(nextPixel, dither));
				store(bottom, 2 * x - 1, convert(mixedAverage, dither));
				store(bottom, 2 * x, convert(mixedAverage, dither));
				pixel = nextPixel;
				mixed = nextMixed;
			}

			store(top, 2 * _width - 1, convert(pixel, dither));
			store(bottom, 2 * _width - 1, convert(mixed, dither));
		}

		counter += _width;
		counter += kDitherPattern[counter & 15];
	}

	// The last row has no row below: both rows of the pair get the same pixels.
	const int top = 2 * (_height - 1), bottom = top + 1;
	uint32 pixel = word(0, _height - 1);

	if (!_odd) {
		for (int x = 0; x + 1 < _width; x++) {
			const uint32 nextPixel = word(x + 1, _height - 1);
			dither = kDitherPattern[(counter + x) & 15];
			const uint32 first = convert(pixel, dither);
			const uint32 second = convert(mean(pixel, nextPixel), dither);

			for (int row = top; row <= bottom; row++) {
				store(row, 2 * x, first);
				store(row, 2 * x + 1, second);
			}

			pixel = nextPixel;
		}

		const uint32 end = convert(pixel, dither);

		for (int row = top; row <= bottom; row++) {
			store(row, 2 * (_width - 1), end);
			store(row, 2 * (_width - 1) + 1, end);
		}

		return;
	}

	dither = kDitherPattern[counter & 15];
	store(top, 0, convert(pixel, dither));
	store(bottom, 0, convert(pixel, dither));

	for (int x = 1; x < _width; x++) {
		const uint32 nextPixel = word(x, _height - 1);
		lastAverage = mean(pixel, nextPixel);
		dither = kDitherPattern[(counter + x) & 15];
		const uint32 average = convert(lastAverage, dither);
		const uint32 current = convert(nextPixel, dither);

		for (int row = top; row <= bottom; row++) {
			store(row, 2 * x - 1, average);
			store(row, 2 * x, current);
		}

		pixel = nextPixel;
	}

	// two pixels past the width of the rectangle
	const uint32 average = convert(lastAverage, dither);
	const uint32 end = convert(pixel, dither);

	for (int row = top; row <= bottom; row++) {
		store(row, 2 * _width - 1, average);
		store(row, 2 * _width, end);
		store(row, 2 * _width + 1, end);
	}
}

} // End of anonymous namespace

void drawDoubledTo16(const Graphics::Surface &source, const Common::Rect &sourceRect, Graphics::Surface &target, const Common::Rect &targetRect, bool dither) {
	Doubler doubler(source, sourceRect, target, targetRect);

	if (dither)
		doubler.drawDithered();
	else
		doubler.drawPlain();
}

} // End of namespace QuickTimeModern

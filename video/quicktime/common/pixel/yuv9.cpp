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

#include "video/quicktime/common/pixel/yuv9.h"

#include "common/util.h"

namespace QuickTime {

namespace {

// The contribution of a chroma sample, in levels of luma: the number of levels that the sample
// stands for rounded to the nearest whole one, the halves up. The sample is the byte less 128.
int16 chromaTerm(int sample, double factor) {
	const double biased = (double)sample * factor + 1024.5;
	return (int16)((int64)biased - 1024);
}

// The offsets that a pass over the rows of a picture takes from the table of noise, one for each
// pixel in order. The cursor looks at where it is at the start of each row and of each block of
// four pixels, and when it is within 12 entries of the end of the table it goes back to an entry
// near the start, which is 17 entries further each time.
class NoiseCursor {
public:
	NoiseCursor(const int8 *table, int start) : _table(table), _position(start), _restart(17) {}

	void checkEnd() {
		if (_position >= LumaNoise::kSize - 12) {
			_position = _restart;
			_restart = (_restart + 17) % 127;
		}
	}

	int next() { return _table[_position++]; }

private:
	const int8 *_table;
	int _position;
	int _restart;
};

// The pieces that a row of pixels is cut into: the pixels before the first one that is at a
// multiple of 8 bytes, blocks of four pixels, and the pixels that are left. A row of 6 pixels or
// less is all head.
struct RowPieces {
	int head;
	int blocks;
	int tail;

	RowPieces(const byte *row, int width) {
		if (width > 6) {
			head = (int)((0u - (uint32)((uintptr)row / 2)) & 3);
			blocks = (width - head) / 4;
			tail = (width - head) % 4;
		} else {
			head = width;
			blocks = 0;
			tail = 0;
		}
	}
};

} // End of anonymous namespace

Yuv9ToRgb::Yuv9ToRgb() : _noise(kNoiseStrength) {
	// the levels 16 to 235 of luma are spread over 0 to 255, and the sum is rounded
	const double span = (double)(kLevelCount - 1);
	for (int i = 0; i < kLevelCount; i++)
		_levels[i] = (byte)(int64)((double)i / span * 255.0 + 0.5);

	for (int i = 0; i < 256; i++) {
		const int sample = i - 128;
		_blueFromCb[i] = chromaTerm(sample, 1.733);
		_greenFromCb[i] = chromaTerm(sample, -0.337);
		_redFromCr[i] = chromaTerm(sample, 1.371);
		_greenFromCr[i] = chromaTerm(sample, -0.698);
	}
}

void Yuv9ToRgb::widen(const byte *plane, int pitch, int columns, int rows, Common::Array<byte> &widened) const {
	// Each row of the plane makes two: the row itself with a sample between every two of its
	// samples, and a row in between the one that was made from it and the next one (the last row is
	// repeated).
	const int widenedPitch = columns * 2;
	widened.resize(widenedPitch * rows * 2);

	for (int row = 0; row < rows; row++) {
		const byte *source = plane + row * pitch;
		byte *out = widened.data() + row * 2 * widenedPitch;
		for (int i = 0; i < columns - 1; i++) {
			out[2 * i] = source[i];
			out[2 * i + 1] = (byte)((source[i] + source[i + 1]) >> 1);
		}

		out[2 * columns - 2] = source[columns - 1];
		out[2 * columns - 1] = source[columns - 1];
	}

	for (int row = 0; row < rows; row++) {
		const byte *first = widened.data() + row * 2 * widenedPitch;
		byte *between = widened.data() + (row * 2 + 1) * widenedPitch;
		if (row == rows - 1) {
			memcpy(between, first, widenedPitch);
			continue;
		}

		const byte *second = first + 2 * widenedPitch;
		for (int i = 0; i < widenedPitch; i++)
			between[i] = (byte)((first[i] + second[i]) >> 1);
	}
}

void Yuv9ToRgb::convert(const byte *luma, int lumaPitch, const byte *u, const byte *v, int chromaPitch, int width, int height, Graphics::Surface &destination) {
	const int columns = (width + 3) / 4;
	const int rows = (height + 3) / 4;
	widen(u, chromaPitch, columns, rows, _widenedU);
	widen(v, chromaPitch, columns, rows, _widenedV);
	const int widenedPitch = columns * 2;

	const Graphics::PixelFormat &format = destination.format;
	for (int y = 0; y < height; y++) {
		const byte *lumaRow = luma + y * lumaPitch;
		const byte *blueRow = _widenedU.data() + (y >> 1) * widenedPitch;
		const byte *redRow = _widenedV.data() + (y >> 1) * widenedPitch;
		uint32 *out = (uint32 *)destination.getBasePtr(0, y);
		for (int x = 0; x < width; x++) {
			const int sample = lumaRow[x];
			const int cb = blueRow[x >> 1];
			const int cr = redRow[x >> 1];
			const byte red = level(sample + _redFromCr[cr]);
			const byte green = level(sample + _greenFromCb[cb] + _greenFromCr[cr]);
			const byte blue = level(sample + _blueFromCb[cb]);
			out[x] = format.RGBToColor(red, green, blue);
		}
	}
}

uint16 Yuv9ToRgb::packWord(int sum, int cb, int cr, const Graphics::PixelFormat &format) const {
	const uint32 red = level5(sum + _redFromCr[cr]);
	const uint32 green = level5(sum + _greenFromCb[cb] + _greenFromCr[cr]);
	const uint32 blue = level5(sum + _blueFromCb[cb]);

	// the 5 bits of green of a 16 bit display are the top ones of its field of 6 bits
	return (uint16)((red << format.rShift) | (green << (format.gShift + 3 - format.gLoss)) | (blue << format.bShift));
}

void Yuv9ToRgb::convertDithered(const byte *luma, int lumaPitch, const byte *u, const byte *v, int chromaPitch, int width, int height,
		Graphics::Surface &destination) {
	if (width <= 0 || height <= 0)
		return;

	const int columns = (width + 3) / 4;
	const int rows = (height + 3) / 4;
	widen(u, chromaPitch, columns, rows, _widenedU);
	widen(v, chromaPitch, columns, rows, _widenedV);
	const int widenedPitch = columns * 2;

	const Graphics::PixelFormat &format = destination.format;
	for (int pass = 0; pass < 2; pass++) {
		NoiseCursor noise(_noise.offsets(), (pass + 1) * (LumaNoise::kSize / 4));
		for (int y = pass; y < height; y += 2) {
			const byte *lumaRow = luma + y * lumaPitch;
			const byte *blueRow = _widenedU.data() + (y >> 1) * widenedPitch;
			const byte *redRow = _widenedV.data() + (y >> 1) * widenedPitch;
			uint16 *out = (uint16 *)destination.getBasePtr(0, y);
			const RowPieces pieces((const byte *)out, width);
			int x = 0;

			noise.checkEnd();
			for (int i = 0; i < pieces.head; i++, x++)
				out[x] = packWord(lumaRow[x] + noise.next(), blueRow[x >> 1], redRow[x >> 1], format);

			for (int i = 0; i < pieces.blocks; i++, x += 4) {
				noise.checkEnd();
				for (int k = 0; k < 4; k++) {
					// the chroma of a pair of pixels is the one of the first of the pair
					const int chroma = (x >> 1) + (k >> 1);
					out[x + k] = packWord(lumaRow[x + k] + noise.next(), blueRow[chroma], redRow[chroma], format);
				}
			}

			for (int i = 0; i < pieces.tail; i++, x++)
				out[x] = packWord(lumaRow[x] + noise.next(), blueRow[x >> 1], redRow[x >> 1], format);
		}
	}
}

} // End of namespace QuickTime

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

#include "video/quicktime/codecs/yuv9_entries.h"

#include "common/util.h"

#include "video/quicktime/codecs/yuv_inverse.h"

namespace QuickTime {

namespace {

// The strength of the noise that the display gives a picture of 256 colours.
const int kNoiseStrength = 8;

// The contribution of a chroma sample, in levels of luma.
int16 chromaTerm(int sample, double factor) {
	const double biased = (double)sample * factor + 1024.5;
	return (int16)((int64)biased - 1024);
}

int clampLevel(int value) {
	return value < 0 ? 0 : (value > 255 ? 255 : value);
}

// What the system adds to the error of an entry before the next one is looked for: at most 64
// either way, and a third or a half of that for a dark colour.
int limitedError(int error, uint sample, int divisor) {
	if (error > 64)
		error = 64;
	else if (error < -64)
		error = -64;

	return sample < 0x40 ? error / divisor : error;
}

// The cut of a colour that the error goes through: it is the colour up to 255, then 255 for 24 more
// places and nothing beyond.
int cutColor(int value) {
	if (value < 0)
		return 0;

	if (value < 256)
		return value;

	return value < 256 + 24 ? 255 : 0;
}

// The pieces that a row of pixels is cut into: the pixels before the first one that is at a
// multiple of 8 bytes, blocks of 8 pixels, and the pixels that are left.
struct RowPieces {
	int head;
	int blocks;
	int tail;

	RowPieces(uint address, int width) {
		if (width > 14) {
			head = (int)((0u - address) & 7);
			blocks = (width - head) / 8;
			tail = (width - head) % 8;
		} else {
			head = width;
			blocks = 0;
			tail = 0;
		}
	}
};

// The offsets of the noise that the chroma of the four pairs of a block takes.
const int kChromaNoise[4] = {3, 1, 3, 5};

// The noise of a plane goes on from pixel to pixel; at the end of the table it starts again a
// little further on.
class NoiseCursor {
public:
	NoiseCursor(const int8 *table, int start) : _table(table), _position(start), _restart(17) {}

	void checkEnd() {
		if (_position >= LumaNoise::kSize - 24) {
			_position = _restart;
			_restart = (_restart + 17) % 127;
		}
	}

	int at(int offset) const { return _table[_position + offset]; }
	int next() { return _table[_position++]; }
	void skip(int count) { _position += count; }

private:
	const int8 *_table;
	int _position;
	int _restart;
};

} // End of anonymous namespace

Yuv9Entries::Yuv9Entries(Version version, const byte *palette, uint colors) : _version(version), _noise(kNoiseStrength) {
	_palette.resize(colors * 3);
	memcpy(_palette.data(), palette, colors * 3);

	// the levels 16 to 235 of luma are spread over 0 to 255 and cut to 5 bits, doubled
	const double span = 219.0;
	for (int i = 0; i < kGuard + 256 + kGuard; i++) {
		const int level = i - kGuard;
		if (level < 16) {
			_luma[i] = 0;
		} else if (level >= 236) {
			_luma[i] = 0x3E;
		} else {
			const double ramp = (double)(level - 16) / span;
			_luma[i] = (byte)(((uint32)(int64)(ramp * 255.0 + 0.5) >> 2) & 0xFE);
		}
	}

	int16 blueFromCb[256], greenFromCb[256], redFromCr[256], greenFromCr[256];
	for (int i = 0; i < 256; i++) {
		blueFromCb[i] = chromaTerm(i - 128, 1.733);
		greenFromCb[i] = chromaTerm(i - 128, -0.337);
		redFromCr[i] = chromaTerm(i - 128, 1.371);
		greenFromCr[i] = chromaTerm(i - 128, -0.698);
	}

	// the cells of 5 bits of blue chroma, red chroma and luma, with their two entries
	const InverseTable inverse(palette, colors);
	_indexed.resize(0x10000);
	uint position = 0;
	for (int cbStep = 0; cbStep < 256; cbStep += 8) {
		const int cb = cbStep | (cbStep >> 5);
		for (int crStep = 0; crStep < 256; crStep += 8) {
			const int cr = crStep | (crStep >> 5);
			for (int lumaStep = 0; lumaStep < 256; lumaStep += 8) {
				const int luma = lumaStep | (lumaStep >> 5);
				const int red = clampLevel(luma + redFromCr[cr]);
				const int green = clampLevel(luma + greenFromCb[cb] + greenFromCr[cr]);
				const int blue = clampLevel(luma + blueFromCb[cb]);

				uint index[4];
				int currentRed = red, currentGreen = green, currentBlue = blue;
				for (int step = 0; step < 4; step++) {
					index[step] = inverse.entry((currentBlue >> 3) | ((currentGreen & 0xF8) << 2) | ((currentRed & 0xF8) << 7));
					if (step == 3)
						break;

					const int redError = limitedError(currentRed - palette[index[step] * 3], red, 2);
					const int greenError = limitedError(currentGreen - palette[index[step] * 3 + 1], green, 2);
					const int blueError = limitedError(currentBlue - palette[index[step] * 3 + 2], blue, 3);
					currentRed = cutColor(red + redError);
					currentGreen = cutColor(green + greenError);
					currentBlue = cutColor(blue + blueError);
				}

				uint second;
				if (index[0] != index[1])
					second = index[1];
				else if (index[0] != index[2])
					second = index[2];
				else
					second = index[3];

				_indexed[position++] = (byte)second;
				_indexed[position++] = (byte)index[0];
			}
		}
	}
}

bool Yuv9Entries::isFor(const byte *palette, uint colors) const {
	return colors * 3 == _palette.size() && memcmp(_palette.data(), palette, _palette.size()) == 0;
}

void Yuv9Entries::widen(const byte *plane, int pitch, int columns, int rows, Common::Array<byte> &widened) const {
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

void Yuv9Entries::convert(const byte *luma, int lumaPitch, const byte *u, const byte *v, int chromaPitch, int width, int height,
		byte *destination, int destinationPitch, uint misalignment) {
	if (width <= 0 || height <= 0)
		return;

	const int columns = (width + 3) / 4;
	const int rows = (height + 3) / 4;
	widen(u, chromaPitch, columns, rows, _widenedU);
	widen(v, chromaPitch, columns, rows, _widenedV);
	const int widenedPitch = columns * 2;

	// The even rows are made first and then the odd ones, each pass with a place of its own in the
	// table of noise. The first pixel of a row takes the entry of the cell that the row says: the
	// pattern goes in pairs of rows, and flips with every pixel.
	for (int pass = 0; pass < 2; pass++) {
		NoiseCursor noise(_noise.offsets(), (pass + 1) * (LumaNoise::kSize / 4));
		for (int y = pass, plane = 0; y < height; y += 2, plane++) {
			const byte *lumaRow = luma + y * lumaPitch;
			const byte *blueRow = _widenedU.data() + (y >> 1) * widenedPitch;
			const byte *redRow = _widenedV.data() + (y >> 1) * widenedPitch;
			byte *out = destination + (size_t)y * destinationPitch;
			const RowPieces pieces((misalignment + (uint)y * (uint)((width + 3) & ~3)) & 7, width);
			const int phase = (plane & 1) ? 0 : 1;
			int x = 0;

			noise.checkEnd();
			for (int i = 0; i < pieces.head; i++, x++) {
				const uint index = ((phase + x) & 1) | lumaBits(lumaRow[x] + noise.next()) |
						8 * (chromaBits(redRow[x >> 1]) | 32 * (chromaBits(blueRow[x >> 1]) & 0xF8));
				out[x] = _indexed[index];
			}

			for (int i = 0; i < pieces.blocks; i++, x += 8) {
				noise.checkEnd();
				uint chroma[4];
				for (int pair = 0; pair < 4; pair++) {
					const int chromaNoise = noise.at(kChromaNoise[pair]);
					const int column = (x >> 1) + pair;
					chroma[pair] = 8 * (chromaBits(redRow[column] + chromaNoise) | 32 * (chromaBits(blueRow[column] + chromaNoise) & 0xF8));
				}

				for (int k = 0; k < 8; k++) {
					const uint index = ((phase + x + k) & 1) | lumaBits(lumaRow[x + k] + noise.at(k)) | chroma[k / 2];
					out[x + k] = _indexed[index];
				}

				// 5.02 moves the 8 entries of a block as a number of 64 bits through the floating
				// point unit, which turns a signalling not-a-number into a quiet one: bit 3 of the
				// seventh entry
				if (_version >= kVersion5_02 && (out[x + 7] & 0x7F) == 0x7F && (out[x + 6] & 0xF8) == 0xF0 &&
						(((out[x + 6] & 7) | out[x + 5] | out[x + 4] | out[x + 3] | out[x + 2] | out[x + 1] | out[x]) != 0))
					out[x + 6] |= 0x08;

				noise.skip(8);
			}

			for (int i = 0; i < pieces.tail; i++, x++) {
				const uint index = ((phase + x) & 1) | lumaBits(lumaRow[x] + noise.next()) |
						8 * (chromaBits(redRow[x >> 1]) | 32 * (chromaBits(blueRow[x >> 1]) & 0xF8));
				out[x] = _indexed[index];
			}
		}
	}
}

} // End of namespace QuickTime

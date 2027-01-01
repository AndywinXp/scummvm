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

#include "video/quicktime/codecs/yuv_entries.h"

#include "common/util.h"

#include "video/quicktime/codecs/yuv_inverse.h"
#include "video/quicktime/common/pixel/yuv.h"

namespace QuickTime {

namespace {

const uint kEntryCells = 0x4000;

// The four entries of a cell as one number; equal entries sit where they are used in pairs.
uint32 packEntries(uint first, uint second, uint third, uint fourth) {
	const uint32 straight = (fourth << 16) | ((third | (first << 16)) << 8);
	if (second == first)
		return second | straight;

	if (first == third || second == fourth)
		return third | (second << 16) | (((first << 16) | fourth) << 8);

	if (fourth == third)
		return second | straight;

	return (second << 16) | fourth | ((third | (first << 16)) << 8);
}

int clampComponent(int value) {
	return value < 0 ? 0 : (value > 255 ? 255 : value);
}

// A quotient as a 16.16 number: a floating point addition rounds it to 2^-17, then it is cut.
int32 fixedQuotient(int32 numerator, int32 denominator) {
	if (denominator == 0)
		return numerator >= 0 ? 0x7FFFFFFF : (int32)0x80000000;

	const bool negative = (((uint32)numerator ^ (uint32)denominator) & 0x80000000u) != 0;
	int32 top = numerator == (int32)0x80000000 ? 0x7FFFFFFF : numerator;
	int32 bottom = denominator == (int32)0x80000000 ? 0x7FFFFFFF : denominator;
	if (top < 0)
		top = -top;

	if (bottom < 0)
		bottom = -bottom;

	const double quotient = (double)top / (double)bottom;
	const double shifted = quotient + 34359738368.0;
	uint64 bits;
	memcpy(&bits, &shifted, sizeof(bits));
	if ((uint32)(bits >> 32) & 0x000FFFFFu)
		return negative ? (int32)0x80000000 : 0x7FFFFFFF;

	const uint32 magnitude = (uint32)bits >> 1;
	return negative ? -(int32)magnitude : (int32)magnitude;
}

} // End of anonymous namespace

YuvEntries::YuvEntries(Version version, const byte *palette, uint colors) {
	_palette.resize(colors * 3);
	memcpy(_palette.data(), palette, colors * 3);

	// 3.0 has no noise: its lookup holds the constant that the noise starts from
	for (uint i = 0; i < kNoiseSize; i++) {
		const double value = (double)(int8)yuvNoiseTable()[i];
		const double scaled = value * 0.3;
		_noise[i] = version >= kVersion4_12 ? (byte)(int64)(scaled + 24.0) : 24;
	}

	// luma: its upper four bits; the guard bytes keep the sums with the noise in range
	for (uint i = 0; i < ARRAYSIZE(_lumaBits); i++)
		_lumaBits[i] = i < kGuard ? 0 : (i >= kGuard + 256 ? 0x3C : (byte)(((i - kGuard) >> 2) & 0x3C));

	// chroma: its upper five bits as a signed number, taken from 128 below the middle of the table
	for (uint i = 0; i < ARRAYSIZE(_chromaBits); i++)
		_chromaBits[i] = i < kGuard ? 0x80 : (i >= kGuard + 256 ? 0x78 : (byte)((((int)i - (int)kGuard - 128) & 0xFF) & 0xF8));

	// the cells: blue chroma, red chroma and luma, from 4, 4 and 8 in steps of 8, 8 and 16
	const InverseTable inverse(palette, colors);
	const YuvToRgb converter(1.0);
	_entries.resize(kEntryCells * 4);
	uint cell = 0;
	for (int cb = 4; cb < 256; cb += 8) {
		for (int cr = 4; cr < 256; cr += 8) {
			for (int luma = 8; luma < 256; luma += 16) {
				byte red, green, blue;
				converter.convert(luma, (int8)(byte)cb, (int8)(byte)cr, red, green, blue);

				// the entry of the colour, then the ones that follow when its error is added again
				uint index[4];
				int nextRed = red, nextGreen = green, nextBlue = blue;
				for (uint step = 0; step < 4; step++) {
					index[step] = inverse.entry((nextBlue >> 3) | ((nextGreen & 0xF8) << 2) | ((nextRed & 0xF8) << 7));
					if (step < 3) {
						nextRed = clampComponent(nextRed - palette[index[step] * 3] + red);
						nextGreen = clampComponent(nextGreen - palette[index[step] * 3 + 1] + green);
						nextBlue = clampComponent(nextBlue - palette[index[step] * 3 + 2] + blue);
					}
				}

				const uint32 packed = packEntries(index[0], index[1], index[2], index[3]);
				for (uint i = 0; i < 4; i++)
					_entries[cell * 4 + i] = (byte)(packed >> (8 * i));

				cell++;
			}
		}
	}
}

YuvEntries::Sampling YuvEntries::plain(int columns, int rows) {
	Sampling sampling;
	sampling.columns = columns;
	sampling.rows = rows;
	sampling.startX = sampling.startY = 0;
	sampling.xStep = sampling.yStep = 0x10000;
	return sampling;
}

YuvEntries::Sampling YuvEntries::scaled(int32 xScale, int32 yScale, const Common::Rect &source, int imageWidth, int imageHeight, int columns, int rows) {
	const int32 one = 0x10000;
	Sampling sampling;
	sampling.columns = columns;
	sampling.rows = rows;

	// the positions are 16.16 numbers of 32 bits that wrap around
	const uint32 wholeWidth = (uint32)imageWidth << 16;
	const uint32 wholeHeight = (uint32)imageHeight << 16;

	// a step of one pixel stays as it is; another is the inverse of the scale, a little shorter so
	// that the last pixel is inside the picture
	if (xScale == one || xScale == -one)
		sampling.xStep = xScale;
	else
		sampling.xStep = fixedQuotient(fixedQuotient((int32)(wholeWidth - 98304), (int32)wholeWidth), xScale);

	if (yScale == one || yScale == -one)
		sampling.yStep = yScale;
	else
		sampling.yStep = fixedQuotient(fixedQuotient((int32)(wholeHeight - one), (int32)wholeHeight), yScale);

	uint32 startX = xScale <= 0 ? ((uint32)source.right << 16) - 1 : (uint32)source.left << 16;
	uint32 startY = yScale <= 0 ? ((uint32)source.bottom << 16) - 1 : (uint32)source.top << 16;
	if (xScale != one && xScale != -one)
		startX += xScale <= 0 ? (uint32)-28672 : 28672u;

	if (yScale != one && yScale != -one)
		startY += yScale <= 0 ? (uint32)-28672 : 28672u;

	sampling.startX = (int32)startX;
	sampling.startY = (int32)startY;
	return sampling;
}

YuvEntries::Sampling YuvEntries::of(const DisplayEntries &display, int imageWidth, int imageHeight) {
	if (display.columns <= 0 || display.rows <= 0)
		return plain(imageWidth, imageHeight);

	return scaled(display.xScale, display.yScale, display.source, imageWidth, imageHeight, display.columns, display.rows);
}

bool YuvEntries::isFor(const byte *palette, uint colors) const {
	return colors * 3 == _palette.size() && memcmp(_palette.data(), palette, _palette.size()) == 0;
}

uint YuvEntries::chromaBits(const byte *group, uint noise) const {
	// the chroma samples are signed; the table starts 104 entries before the one of the sample 0
	const byte blue = _chromaBits[kGuard + 104 + (int8)group[1] + noise];
	const byte red = _chromaBits[kGuard + 104 + (int8)group[3] + noise];
	return 8 * (red | (32 * blue));
}

void YuvEntries::convert(const byte *source, int sourcePitch, int sourceRows, const Sampling &sampling, byte *destination,
		int destinationPitch, uint misalignment) const {
	// a short row is single pixels; a longer one starts with the pixels that reach a multiple of 8
	int head = sampling.columns;
	int blocks = 0;
	int tail = 0;
	if (sampling.columns > 22) {
		head = misalignment != 0 ? 8 - (int)misalignment : 0;
		blocks = (sampling.columns - head) >> 3;
		tail = (sampling.columns - head) & 7;
	}

	// the first pixel of a row has the phase of the row, and the phase goes up with every pixel
	static const byte kRowPhase[4] = {0, 2, 1, 3};

	// the noise goes on from pixel to pixel and from row to row; at the end of the table it starts
	// again a little further on
	uint noise = 0;
	uint restart = 17;
	const int lastColumn = sourcePitch / 2 - 1;
	const uint32 step = (uint32)sampling.xStep;
	uint32 rowPosition = (uint32)sampling.startY;
	for (int y = 0; y < sampling.rows; y++, rowPosition += (uint32)sampling.yStep) {
		const int sourceRow = (int16)(rowPosition >> 16);
		byte *pixels = destination + (size_t)y * destinationPitch;
		uint phase = kRowPhase[y & 3];

		// a row that the picture does not have is not drawn, and does not use the noise either
		if (sourceRow < 0 || sourceRow >= sourceRows)
			continue;

		const byte *row = source + (size_t)sourceRow * sourcePitch;
		uint32 position = (uint32)sampling.startX;
		int x = 0;

		for (int i = 0; i < head; i++, x++, position += step) {
			const int column = CLIP<int>((int32)position >> 16, 0, lastColumn);
			const uint luma = lumaBits(noiseAt(noise), row[2 * column]);
			pixels[x] = _entries[luma | chromaBits(row + 4 * (column >> 1), noiseAt(noise)) | phase];
			phase = (phase + 1) & 3;
			noise++;
		}

		for (int block = 0; block < blocks; block++) {
			if (block > 0 && noise >= kNoiseSize - kGuard) {
				noise = restart;
				restart = (restart + 17) % 128;
			}

			// a pair of pixels has one chroma sample, which takes the noise of the first pixel
			for (int pair = 0; pair < 4; pair++, x += 2, position += 2 * step) {
				const int first = CLIP<int>((int32)position >> 16, 0, lastColumn);
				const int second = CLIP<int>((int32)(position + step) >> 16, 0, lastColumn);
				const uint chroma = chromaBits(row + 4 * (first >> 1), noiseAt(noise));
				pixels[x] = _entries[lumaBits(noiseAt(noise), row[2 * first]) | chroma | phase];
				phase = (phase + 1) & 3;
				pixels[x + 1] = _entries[lumaBits(noiseAt(noise + 1), row[2 * second]) | chroma | phase];
				phase = (phase + 1) & 3;
				noise += 2;
			}
		}

		// the last pixels of a row take the noise that is there without going on
		for (int i = 0; i < tail; i++, x++, position += step) {
			const int column = CLIP<int>((int32)position >> 16, 0, lastColumn);
			const uint luma = lumaBits(noiseAt(noise), row[2 * column]);
			pixels[x] = _entries[luma | chromaBits(row + 4 * (column >> 1), noiseAt(noise)) | phase];
			phase = (phase + 1) & 3;
		}
	}
}

} // End of namespace QuickTime

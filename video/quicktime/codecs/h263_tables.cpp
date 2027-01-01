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

#include "video/quicktime/codecs/h263_tables.h"

#include "common/util.h"

namespace QuickTime {

namespace {

// The codes of the macroblock types and the chroma patterns of a picture without prediction: the
// value is the type minus 3 times 4, plus the pattern; the last code is the one that fills a row.
const H263VlcRow kIntraMacroblockRows[] = {
	{0x1, 1, 0}, {0x1, 3, 1}, {0x2, 3, 2}, {0x3, 3, 3}, {0x1, 4, 4}, {0x1, 6, 5}, {0x2, 6, 6}, {0x3, 6, 7},
	{0x1, 9, 8}
};

// The same in a picture with prediction: the value is the type times 4 plus the pattern, and 20
// stands for the code that fills a row.
const H263VlcRow kInterMacroblockRows[] = {
	{0x1, 1, 0}, {0x2, 3, 8}, {0x3, 3, 4}, {0x2, 4, 2}, {0x3, 4, 1}, {0x3, 5, 12}, {0x4, 6, 16}, {0x5, 6, 3},
	{0x3, 7, 15}, {0x4, 7, 10}, {0x5, 7, 9}, {0x6, 7, 6}, {0x7, 7, 5}, {0x3, 8, 14}, {0x4, 8, 13}, {0x5, 8, 11},
	{0x1, 9, 20}, {0x2, 9, 19}, {0x3, 9, 18}, {0x4, 9, 17}, {0x5, 9, 7}
};

// The luma blocks of a macroblock that have coefficients, the first block being the highest bit.
const H263VlcRow kLumaPatternRows[] = {
	{0x3, 2, 15}, {0x3, 4, 0}, {0x4, 4, 12}, {0x5, 4, 10}, {0x6, 4, 14}, {0x7, 4, 5}, {0x8, 4, 13}, {0x9, 4, 3},
	{0xA, 4, 11}, {0xB, 4, 7}, {0x2, 5, 8}, {0x3, 5, 4}, {0x4, 5, 2}, {0x5, 5, 1}, {0x2, 6, 6}, {0x3, 6, 9}
};

// The difference of a vector component in half samples. The value is the difference as a number of
// 6 bits: the codes of a difference and of the one that is 64 lower have the same bits but for the
// last one, and the decoder picks the one that gives a vector in range.
const H263VlcRow kMotionVectorRows[] = {
	{0x1, 1, 0}, {0x2, 3, 1}, {0x3, 3, 63}, {0x2, 4, 2}, {0x3, 4, 62}, {0x2, 5, 3}, {0x3, 5, 61}, {0x6, 7, 4},
	{0x7, 7, 60}, {0x6, 8, 7}, {0x7, 8, 57}, {0x8, 8, 6}, {0x9, 8, 58}, {0xA, 8, 5}, {0xB, 8, 59},
	{0x12, 10, 10}, {0x13, 10, 54}, {0x14, 10, 9}, {0x15, 10, 55}, {0x16, 10, 8}, {0x17, 10, 56}, {0x8, 11, 24},
	{0x9, 11, 40}, {0xA, 11, 23}, {0xB, 11, 41}, {0xC, 11, 22}, {0xD, 11, 42}, {0xE, 11, 21}, {0xF, 11, 43},
	{0x10, 11, 20}, {0x11, 11, 44}, {0x12, 11, 19}, {0x13, 11, 45}, {0x14, 11, 18}, {0x15, 11, 46},
	{0x16, 11, 17}, {0x17, 11, 47}, {0x18, 11, 16}, {0x19, 11, 48}, {0x1A, 11, 15}, {0x1B, 11, 49},
	{0x1C, 11, 14}, {0x1D, 11, 50}, {0x1E, 11, 13}, {0x1F, 11, 51}, {0x20, 11, 12}, {0x21, 11, 52},
	{0x22, 11, 11}, {0x23, 11, 53}, {0x4, 12, 30}, {0x5, 12, 34}, {0x6, 12, 29}, {0x7, 12, 35}, {0x8, 12, 28},
	{0x9, 12, 36}, {0xA, 12, 27}, {0xB, 12, 37}, {0xC, 12, 26}, {0xD, 12, 38}, {0xE, 12, 25}, {0xF, 12, 39},
	{0x5, 13, 32}, {0x6, 13, 31}, {0x7, 13, 33}
};

// The codes of the transform coefficients without the sign bit that follows each of them.
const H263CoefficientRow kCoefficientRows[] = {
	{0x2, 2, 0, 0, 1}, {0x6, 3, 0, 1, 1}, {0x7, 4, 1, 0, 1}, {0xE, 4, 0, 2, 1}, {0xF, 4, 0, 0, 2}, {0xB, 5, 0, 5, 1},
	{0xC, 5, 0, 4, 1}, {0xD, 5, 0, 3, 1}, {0xC, 6, 1, 4, 1}, {0xD, 6, 1, 3, 1}, {0xE, 6, 1, 2, 1}, {0xF, 6, 1, 1, 1},
	{0x10, 6, 0, 9, 1}, {0x11, 6, 0, 8, 1}, {0x12, 6, 0, 7, 1}, {0x13, 6, 0, 6, 1}, {0x14, 6, 0, 1, 2},
	{0x15, 6, 0, 0, 3}, {0x10, 7, 1, 8, 1}, {0x11, 7, 1, 7, 1}, {0x12, 7, 1, 6, 1}, {0x13, 7, 1, 5, 1},
	{0x14, 7, 0, 12, 1}, {0x15, 7, 0, 11, 1}, {0x16, 7, 0, 10, 1}, {0x17, 7, 0, 0, 4}, {0x13, 8, 1, 16, 1},
	{0x14, 8, 1, 15, 1}, {0x15, 8, 1, 14, 1}, {0x16, 8, 1, 13, 1}, {0x17, 8, 1, 12, 1}, {0x18, 8, 1, 11, 1},
	{0x19, 8, 1, 10, 1}, {0x1A, 8, 1, 9, 1}, {0x1B, 8, 0, 14, 1}, {0x1C, 8, 0, 13, 1}, {0x1D, 8, 0, 2, 2},
	{0x1E, 8, 0, 1, 3}, {0x1F, 8, 0, 0, 5}, {0x11, 9, 1, 24, 1}, {0x12, 9, 1, 23, 1}, {0x13, 9, 1, 22, 1},
	{0x14, 9, 1, 21, 1}, {0x15, 9, 1, 20, 1}, {0x16, 9, 1, 19, 1}, {0x17, 9, 1, 18, 1}, {0x18, 9, 1, 17, 1},
	{0x19, 9, 1, 0, 2}, {0x1A, 9, 0, 22, 1}, {0x1B, 9, 0, 21, 1}, {0x1C, 9, 0, 20, 1}, {0x1D, 9, 0, 19, 1},
	{0x1E, 9, 0, 18, 1}, {0x1F, 9, 0, 17, 1}, {0x20, 9, 0, 16, 1}, {0x21, 9, 0, 15, 1}, {0x22, 9, 0, 4, 2},
	{0x23, 9, 0, 3, 2}, {0x24, 9, 0, 0, 7}, {0x25, 9, 0, 0, 6}, {0x4, 10, 1, 28, 1}, {0x5, 10, 1, 27, 1},
	{0x6, 10, 1, 26, 1}, {0x7, 10, 1, 25, 1}, {0x8, 10, 0, 9, 2}, {0x9, 10, 0, 8, 2}, {0xA, 10, 0, 7, 2},
	{0xB, 10, 0, 6, 2}, {0xC, 10, 0, 5, 2}, {0xD, 10, 0, 3, 3}, {0xE, 10, 0, 2, 3}, {0xF, 10, 0, 1, 4},
	{0x20, 10, 0, 0, 9}, {0x21, 10, 0, 0, 8}, {0x4, 11, 1, 1, 2}, {0x5, 11, 1, 0, 3}, {0x6, 11, 0, 0, 11},
	{0x7, 11, 0, 0, 10}, {0x20, 11, 0, 0, 12}, {0x21, 11, 0, 1, 5}, {0x22, 11, 0, 23, 1}, {0x23, 11, 0, 24, 1},
	{0x24, 11, 1, 29, 1}, {0x25, 11, 1, 30, 1}, {0x26, 11, 1, 31, 1}, {0x27, 11, 1, 32, 1}, {0x50, 12, 0, 1, 6},
	{0x51, 12, 0, 2, 4}, {0x52, 12, 0, 4, 3}, {0x53, 12, 0, 5, 3}, {0x54, 12, 0, 6, 3}, {0x55, 12, 0, 10, 2},
	{0x56, 12, 0, 25, 1}, {0x57, 12, 0, 26, 1}, {0x58, 12, 1, 33, 1}, {0x59, 12, 1, 34, 1}, {0x5A, 12, 1, 35, 1},
	{0x5B, 12, 1, 36, 1}, {0x5C, 12, 1, 37, 1}, {0x5D, 12, 1, 38, 1}, {0x5E, 12, 1, 39, 1}, {0x5F, 12, 1, 40, 1}
};

// The escape code of the coefficients: 7 bits, then the last flag, the run and the level spelled
// out.
const uint16 kEscapeCode = 0x3;
const uint kEscapeLength = 7;

// 256 divided by the square root of two
const double kHalfStep = 181.01933598375618;

} // End of anonymous namespace

const uint8 kH263Zigzag[64] = {
	0, 1, 8, 16, 9, 2, 3, 10,
	17, 24, 32, 25, 18, 11, 4, 5,
	12, 19, 26, 33, 40, 48, 41, 34,
	27, 20, 13, 6, 7, 14, 21, 28,
	35, 42, 49, 56, 57, 50, 43, 36,
	29, 22, 15, 23, 30, 37, 44, 51,
	58, 59, 52, 45, 38, 31, 39, 46,
	53, 60, 61, 54, 47, 55, 62, 63
};

const int kH263ChromaRounding[16] = {
	0, 0, 0, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 2, 2
};

const int kH263ObmcOwn[64] = {
	4, 5, 5, 5, 5, 5, 5, 4,
	5, 5, 5, 5, 5, 5, 5, 5,
	5, 5, 6, 6, 6, 6, 5, 5,
	5, 5, 6, 6, 6, 6, 5, 5,
	5, 5, 6, 6, 6, 6, 5, 5,
	5, 5, 6, 6, 6, 6, 5, 5,
	5, 5, 5, 5, 5, 5, 5, 5,
	4, 5, 5, 5, 5, 5, 5, 4
};

const int kH263ObmcAbove[32] = {
	2, 2, 2, 2, 2, 2, 2, 2,
	1, 1, 2, 2, 2, 2, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1
};

const int kH263ObmcBelow[32] = {
	1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 2, 2, 2, 2, 1, 1,
	2, 2, 2, 2, 2, 2, 2, 2
};

const int kH263ObmcSide[64] = {
	2, 1, 1, 1, 1, 1, 1, 2,
	2, 2, 1, 1, 1, 1, 2, 2,
	2, 2, 1, 1, 1, 1, 2, 2,
	2, 2, 1, 1, 1, 1, 2, 2,
	2, 2, 1, 1, 1, 1, 2, 2,
	2, 2, 1, 1, 1, 1, 2, 2,
	2, 2, 1, 1, 1, 1, 2, 2,
	2, 1, 1, 1, 1, 1, 1, 2
};

void H263Vlc::build(const H263VlcRow *rows, uint count, uint bits) {
	_bits = bits;
	_value.clear();
	_length.clear();
	_invalid.clear();
	_value.resize(1u << bits);
	_length.resize(1u << bits);
	_invalid.resize(1u << bits);
	for (uint i = 0; i < _value.size(); i++) {
		_value[i] = 0;
		_length[i] = 0;
		_invalid[i] = (uint8)bits;
	}

	for (uint i = 0; i < count; i++) {
		const uint spare = bits - rows[i].length;
		const uint first = (uint)rows[i].code << spare;
		for (uint tail = 0; tail < (1u << spare); tail++) {
			_value[first + tail] = rows[i].value;
			_length[first + tail] = rows[i].length;
		}
	}
}

void H263CoefficientVlc::build() {
	_entries.clear();
	_entries.resize(1u << kBits);
	for (uint i = 0; i < _entries.size(); i++) {
		_entries[i].length = 0;
		_entries[i].last = 0;
		_entries[i].run = 0;
		_entries[i].level = 0;
	}

	// every code is followed by a sign bit, which is part of what is looked up
	for (uint i = 0; i < ARRAYSIZE(kCoefficientRows); i++) {
		const H263CoefficientRow &row = kCoefficientRows[i];
		const uint length = row.length + 1u;
		const uint spare = kBits - length;
		for (uint sign = 0; sign < 2; sign++) {
			const uint first = (((uint)row.code << 1) | sign) << spare;
			for (uint tail = 0; tail < (1u << spare); tail++) {
				Entry &entry = _entries[first + tail];
				entry.length = (uint8)length;
				entry.last = row.last;
				entry.run = row.run;
				entry.level = (uint8)(row.level | (sign ? 0x80 : 0));
			}
		}
	}

	const uint spare = kBits - kEscapeLength;
	for (uint tail = 0; tail < (1u << spare); tail++) {
		Entry &entry = _entries[((uint)kEscapeCode << spare) + tail];
		entry.length = (uint8)kEscapeLength;
		entry.last = 0;
		entry.run = 0;
		entry.level = 0;
	}
}

bool H263CoefficientVlc::read(H263Bits &stream, H263Coefficient &coefficient) const {
	const Entry &entry = _entries[stream.peek(kBits)];
	if (!entry.length) {
		stream.skip(kBits);
		return false;
	}

	stream.skip(entry.length);
	if (!entry.level) {
		coefficient.last = stream.getBit() != 0;
		coefficient.run = (int)stream.get(6);
		coefficient.level = (int8)stream.get(8);
		return true;
	}

	coefficient.last = entry.last != 0;
	coefficient.run = entry.run;
	coefficient.level = (entry.level & 0x80) ? -(int)(entry.level & 0x7F) : (int)entry.level;
	return true;
}

H263Tables::H263Tables() {
	intraMacroblock.build(kIntraMacroblockRows, ARRAYSIZE(kIntraMacroblockRows), 9);
	interMacroblock.build(kInterMacroblockRows, ARRAYSIZE(kInterMacroblockRows), 9);
	lumaPattern.build(kLumaPatternRows, ARRAYSIZE(kLumaPatternRows), 6);
	motionVector.build(kMotionVectorRows, ARRAYSIZE(kMotionVectorRows), 13);

	// eleven zeros are no code, and the twelfth bit is read to see
	motionVector.setInvalidLength(0, 3, 12);
	coefficient.build();

	memset(_full, 0, sizeof(_full));
	memset(_half, 0, sizeof(_half));

	// The reconstruction level of a quantized level L is (2|L| + 1) times the quantizer, less one
	// for an even quantizer, with the sign of L. Both tables hold it with eight more bits, the
	// second one scaled by the root of a half and rounded away from zero.
	for (int quantizer = 1; quantizer < 32; quantizer++) {
		const double scale = (double)quantizer;
		const double even = (quantizer & 1) ? 0.0 : 1.0;
		for (int index = 0; index < 128; index++) {
			const double multiple = (double)(128 - index);
			const double level = -((multiple + multiple + 1.0) * scale - even);
			_full[quantizer][index] = (int32)(level * 256.0 - 0.5);
			_half[quantizer][index] = (int32)(level * kHalfStep - 0.5);
		}

		for (int index = 129; index < 256; index++) {
			const double multiple = (double)(index - 128);
			const double level = (multiple + multiple + 1.0) * scale - even;
			_full[quantizer][index] = (int32)(level * 256.0 + 0.5);
			_half[quantizer][index] = (int32)(level * kHalfStep + 0.5);
		}
	}
}

} // End of namespace QuickTime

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

#include "common/endian.h"

#include "video/quicktime/vr/warp_kernels.h"

namespace QuickTimeVr {

namespace {

// The pixels are read and written as the little endian words of memory, whatever the host is.
inline uint32 load16(const byte *p) {
	return READ_LE_UINT16(p);
}

inline uint32 load32(const byte *p) {
	return READ_LE_UINT32(p);
}

inline void store16(byte *p, uint32 value) {
	WRITE_LE_UINT16(p, (uint16)value);
}

inline void store32(byte *p, uint32 value) {
	WRITE_LE_UINT32(p, value);
}

// The layouts of the column warp: how many bytes a pixel has, how it is copied and how two pixels
// are mixed. The channels of a pixel are mixed in one word, with the carry of a channel kept out of
// the next by a mask.

struct Column8 {
	enum { kBytes = 1, kBlends = 0 };

	static void copy(byte *destination, const byte *source) {
		destination[0] = source[0];
	}

	static void blend(const byte *a, const byte *b, byte *destination) {
		destination[0] = a[0];
	}

	static void averageLast(const byte *a, const byte *b, byte *destination) {
		blend(a, b, destination);
	}
};

// The 5-5-5 word stored big endian, read as a little endian one: the green is split between the two
// bytes, so the channels are spread over 32 bits before they are added.
struct ColumnRaw16 {
	enum { kBytes = 2, kBlends = 1 };

	static void copy(byte *destination, const byte *source) {
		destination[0] = source[0];
		destination[1] = source[1];
	}

	static uint32 spread(uint32 pixel) {
		return (pixel | (pixel << 16)) & 0x1F03E07Cu;
	}

	static void blend(const byte *a, const byte *b, byte *destination) {
		const uint32 sum = (spread(load16(a)) + spread(load16(b))) >> 1;
		store16(destination, (sum & 0xE07Cu) | ((sum >> 16) & 0x1F03u));
	}

	static void averageLast(const byte *a, const byte *b, byte *destination) {
		blend(a, b, destination);
	}
};

struct ColumnLe555 {
	enum { kBytes = 2, kBlends = 1 };

	static void copy(byte *destination, const byte *source) {
		destination[0] = source[0];
		destination[1] = source[1];
	}

	static void blend(const byte *a, const byte *b, byte *destination) {
		const uint32 pa = load16(a);
		const uint32 pb = load16(b);
		store16(destination, (pa + pb - ((pa ^ pb) & 0x8420u)) >> 1);
	}

	static void averageLast(const byte *a, const byte *b, byte *destination) {
		blend(a, b, destination);
	}
};

struct ColumnLe565 {
	enum { kBytes = 2, kBlends = 1 };

	static void copy(byte *destination, const byte *source) {
		destination[0] = source[0];
		destination[1] = source[1];
	}

	static void blend(const byte *a, const byte *b, byte *destination) {
		const uint32 pa = load16(a);
		const uint32 pb = load16(b);
		store16(destination, (pa >> 1) + (pb >> 1) - ((uint16)((pa ^ pb) & 0x820u) >> 1));
	}

	static void averageLast(const byte *a, const byte *b, byte *destination) {
		blend(a, b, destination);
	}
};

// Both 24-bit layouts: the mix is done in a word whose fourth byte is zero.
struct Column24 {
	enum { kBytes = 3, kBlends = 1 };

	static void copy(byte *destination, const byte *source) {
		destination[0] = source[0];
		destination[1] = source[1];
		destination[2] = source[2];
	}

	static uint32 mix(uint32 a, uint32 b) {
		return (a >> 1) + (b >> 1) - (((a ^ b) & 0x1010100u) >> 1);
	}

	static uint32 word(const byte *p) {
		return (uint32)p[0] | ((uint32)p[1] << 8) | ((uint32)p[2] << 16);
	}

	static void put(byte *destination, uint32 value) {
		destination[0] = (byte)value;
		destination[1] = (byte)(value >> 8);
		destination[2] = (byte)(value >> 16);
	}

	static void blend(const byte *a, const byte *b, byte *destination) {
		put(destination, mix(word(a), word(b)));
	}

	// The last pixel of an averaged row takes the second byte of its first row for its third byte
	// as well.
	static void averageLast(const byte *a, const byte *b, byte *destination) {
		const uint32 pa = (uint32)a[0] | ((uint32)a[1] << 8) | ((uint32)a[1] << 16);
		put(destination, mix(pa, word(b)));
	}
};

// The four 32-bit layouts: the mix drops the carry of the first byte of the word.
struct Column32 {
	enum { kBytes = 4, kBlends = 1 };

	static void copy(byte *destination, const byte *source) {
		store32(destination, load32(source));
	}

	static void blend(const byte *a, const byte *b, byte *destination) {
		const uint32 pa = load32(a);
		const uint32 pb = load32(b);
		store32(destination, (pa >> 1) + (pb >> 1) - (((pa ^ pb) & 0x1010100u) >> 1));
	}

	static void averageLast(const byte *a, const byte *b, byte *destination) {
		blend(a, b, destination);
	}
};

template<class Pixel>
struct ColumnLoops {
	static void row(uint32 count, const byte *source, uint32 position, int32 step, byte *destination, int32 destinationStride) {
		for (uint32 i = 0; i < count; i++) {
			Pixel::copy(destination, source + Pixel::kBytes * (position >> 16));
			destination += destinationStride;
			position += (uint32)step;
		}
	}

	static void rowBlend(uint32 count, const byte *source, uint32 position, int32 step, byte *destination, int32 destinationStride) {
		for (uint32 i = 0; i < count; i++) {
			const byte *pixel = source + Pixel::kBytes * (position >> 16);
			if (Pixel::kBlends && (position & 0x8000) != 0)
				Pixel::blend(pixel, pixel + Pixel::kBytes, destination);
			else
				Pixel::copy(destination, pixel);

			destination += destinationStride;
			position += (uint32)step;
		}
	}

	static void pairShared(uint32 count, const byte *sourceA, const byte *sourceB, uint32 position, int32 step, byte *destination, int32 destinationStride) {
		for (uint32 i = 0; i < count; i++) {
			const int32 offset = Pixel::kBytes * (position >> 16);
			Pixel::copy(destination, sourceA + offset);
			Pixel::copy(destination + Pixel::kBytes, sourceB + offset);
			destination += destinationStride;
			position += (uint32)step;
		}
	}

	static void pair(uint32 count, const byte *sourceA, uint32 positionA, int32 stepA, const byte *sourceB, uint32 positionB, int32 stepB,
	                 byte *destination, int32 destinationStride) {
		for (uint32 i = 0; i < count; i++) {
			Pixel::copy(destination, sourceA + Pixel::kBytes * (positionA >> 16));
			Pixel::copy(destination + Pixel::kBytes, sourceB + Pixel::kBytes * (positionB >> 16));
			destination += destinationStride;
			positionA += (uint32)stepA;
			positionB += (uint32)stepB;
		}
	}

	static void pairBlend(uint32 count, const byte *sourceA, uint32 positionA, int32 stepA, const byte *sourceB, uint32 positionB, int32 stepB,
	                      byte *destination, int32 destinationStride) {
		rowBlend(count, sourceA, positionA, stepA, destination, destinationStride);
		rowBlend(count, sourceB, positionB, stepB, destination + Pixel::kBytes, destinationStride);
	}

	static void average(int32 count, const byte *rowA, const byte *rowB, byte *destination) {
		if (count <= 0)
			return;

		for (int32 i = 0; i < count - 1; i++)
			Pixel::blend(rowA + Pixel::kBytes * i, rowB + Pixel::kBytes * i, destination + Pixel::kBytes * i);

		Pixel::averageLast(rowA + Pixel::kBytes * (count - 1), rowB + Pixel::kBytes * (count - 1), destination + Pixel::kBytes * (count - 1));
	}

	// A layout that is never blended draws its two columns with the position of the first one at
	// every quality.
	static void pairSharedAtAnyQuality(uint32 count, const byte *sourceA, uint32 positionA, int32 stepA, const byte *sourceB, uint32 positionB, int32 stepB,
	                                   byte *destination, int32 destinationStride) {
		pairShared(count, sourceA, sourceB, positionA, stepA, destination, destinationStride);
	}

	static const ColumnKernels *kernels() {
		static const ColumnKernels set = {Pixel::kBytes, Pixel::kBlends != 0, row, Pixel::kBlends ? rowBlend : row, pairShared,
		                                  Pixel::kBlends ? pair : pairSharedAtAnyQuality, Pixel::kBlends ? pairBlend : pairSharedAtAnyQuality, average};
		return &set;
	}
};


// The layouts of the quad warp: each one copies a pixel, averages the pixels of a quadrant of the
// half pixel grid and blends the four pixels around a position by sixteenths. The blend reads the
// second row only when the weight of it is not zero.

struct Quad8 {
	enum { kBytes = 1 };

	static void copy(byte *destination, const byte *p) {
		destination[0] = p[0];
	}

	static void average(const byte *p, int32 rowBytes, int32 quadrant, byte *destination) {
		copy(destination, p);
	}

	static void blend(int32 weightX, int32 weightY, const byte *p, int32 rowBytes, byte *destination) {
		copy(destination, p);
	}
};

struct QuadLe555 {
	enum { kBytes = 2 };

	static void copy(byte *destination, const byte *p) {
		store16(destination, load16(p));
	}

	static uint32 mix(uint32 a, uint32 b) {
		return (a + b - ((a ^ b) & 0x8420u)) >> 1;
	}

	static void average(const byte *p, int32 rowBytes, int32 quadrant, byte *destination) {
		uint32 value;
		switch (quadrant) {
		case 0:
			value = load16(p);
			break;
		case 1:
			value = mix(load16(p), load16(p + 2));
			break;
		case 2:
			value = mix(load16(p), load16(p + rowBytes));
			break;
		default: {
			const uint32 top = mix(load16(p), load16(p + 2));
			const uint32 bottom = mix(load16(p + rowBytes), load16(p + rowBytes + 2));
			value = (top + bottom - (((uint16)top ^ (uint16)bottom) & 0x8420u)) >> 1;
			break;
		}
		}

		store16(destination, value);
	}

	static void blend(int32 weightX, int32 weightY, const byte *p, int32 rowBytes, byte *destination) {
		const uint32 wx = (uint32)weightX;
		const uint32 wy = (uint32)weightY;
		const uint32 upperRow = (((spread(load16(p)) * (16 - wx) + spread(load16(p + 2)) * wx) & 0x3F07E1F8u) >> 3);
		uint32 lowerRow = 0;
		if (wy != 0)
			lowerRow = (((spread(load16(p + rowBytes)) * (16 - wx) + spread(load16(p + rowBytes + 2)) * wx) & 0x3F07E1F8u) >> 3);

		const uint32 result = ((wy * lowerRow + (16 - wy) * upperRow + 33570832u) & 0x7C0F83E0u) >> 5;
		store16(destination, (result >> 16) | result);
	}

	static uint32 spread(uint32 pixel) {
		return (pixel | (pixel << 16)) & 0x3E07C1Fu;
	}
};

struct QuadLe565 {
	enum { kBytes = 2 };

	static void copy(byte *destination, const byte *p) {
		store16(destination, load16(p));
	}

	static uint32 mix(uint32 a, uint32 b) {
		return (a + b - ((a ^ b) & 0x820u)) >> 1;
	}

	static void average(const byte *p, int32 rowBytes, int32 quadrant, byte *destination) {
		uint32 value;
		switch (quadrant) {
		case 0:
			value = load16(p);
			break;
		case 1:
			value = mix(load16(p), load16(p + 2));
			break;
		case 2:
			value = mix(load16(p), load16(p + rowBytes));
			break;
		default: {
			const uint32 top = mix(load16(p), load16(p + 2));
			const uint32 bottom = mix(load16(p + rowBytes), load16(p + rowBytes + 2));
			value = (top + bottom - ((top ^ bottom) & 0x10820u)) >> 1;
			break;
		}
		}

		store16(destination, value);
	}

	static uint32 spread(uint32 pixel) {
		return (pixel | (pixel << 16)) & 0x7E0F81Fu;
	}

	static void blend(int32 weightX, int32 weightY, const byte *p, int32 rowBytes, byte *destination) {
		const uint32 wx = (uint32)weightX;
		const uint32 wy = (uint32)weightY;
		const uint32 upperRow = (((spread(load16(p)) * (16 - wx) + spread(load16(p + 2)) * wx) & 0x7F0FC1F8u) >> 3);
		uint32 lowerRow = 0;
		if (wy != 0)
			lowerRow = (((spread(load16(p + rowBytes)) * (16 - wx) + spread(load16(p + rowBytes + 2)) * wx) & 0x7F0FC1F8u) >> 3);

		const uint32 result = ((wy * lowerRow + (16 - wy) * upperRow + 33587216u) & 0xFC1F03FFu) >> 5;
		store16(destination, (result >> 16) | result);
	}
};

// The big endian 16-bit layouts, read as little endian words: the channels are spread over 32 bits
// by a mask to be added.
template<uint32 kMask, uint32 kResultMask>
struct QuadSpread16 {
	enum { kBytes = 2 };

	static void copy(byte *destination, const byte *p) {
		store16(destination, load16(p));
	}

	static uint32 mix(uint32 a, uint32 b) {
		const uint32 sum = ((a | (a << 16)) & kMask) + ((b | (b << 16)) & kMask);
		return ((sum & kResultMask) >> 1) | ((sum & kResultMask) >> 17);
	}

	static void average(const byte *p, int32 rowBytes, int32 quadrant, byte *destination) {
		uint32 value;
		switch (quadrant) {
		case 0:
			value = load16(p);
			break;
		case 1:
			value = mix(load16(p), load16(p + 2));
			break;
		case 2:
			value = mix(load16(p), load16(p + rowBytes));
			break;
		default: {
			const uint32 top = mix(load16(p), load16(p + 2));
			const uint32 bottom = mix(load16(p + rowBytes), load16(p + rowBytes + 2));
			value = mix(bottom, top);
			break;
		}
		}

		store16(destination, value);
	}
};

struct QuadRaw555 : QuadSpread16<0x1F03E07Cu, 0x3E07C0F8u> {
	static uint32 spread(uint32 pixel) {
		return ((pixel << 14) | (pixel >> 2)) & 0x7C0F81Fu;
	}

	static void blend(int32 weightX, int32 weightY, const byte *p, int32 rowBytes, byte *destination) {
		const uint32 wx = (uint32)weightX;
		const uint32 wy = (uint32)weightY;
		const uint32 upperRow = (((spread(load16(p)) * (16 - wx) + spread(load16(p + 2)) * wx) & 0x7E0FC1F8u) >> 3);
		uint32 lowerRow = 0;
		if (wy != 0)
			lowerRow = (((spread(load16(p + rowBytes)) * (16 - wx) + spread(load16(p + rowBytes + 2)) * wx) & 0x7E0FC1F8u) >> 3);

		const uint32 result = ((wy * lowerRow + (16 - wy) * upperRow + 67141648u) & 0xF81F03E7u) >> 3;
		store16(destination, (result >> 16) | result);
	}
};

struct QuadBe565 : QuadSpread16<0x1F07E0F8u, 0x3E0FC1F0u> {
	static uint32 spread(uint32 pixel) {
		return ((pixel >> 3) | (pixel << 13)) & 0x3E0FC1Fu;
	}

	static void blend(int32 weightX, int32 weightY, const byte *p, int32 rowBytes, byte *destination) {
		const uint32 wx = (uint32)weightX;
		const uint32 wy = (uint32)weightY;
		const uint32 upperRow = (((spread(load16(p)) * (16 - wx) + spread(load16(p + 2)) * wx) & 0x3F0FE1F8u) >> 3);
		uint32 lowerRow = 0;
		if (wy != 0)
			lowerRow = (((spread(load16(p + rowBytes)) * (16 - wx) + spread(load16(p + rowBytes + 2)) * wx) & 0x3F0FE1F8u) >> 3);

		const uint32 result = ((wy * lowerRow + (16 - wy) * upperRow + 33570832u) & 0x7C1F83E0u) >> 2;
		store16(destination, (result >> 16) | result);
	}
};

// The 32-bit layouts with the alpha byte last in memory: the pixels are added whole and the carry
// between the channels is cut with a mask.
struct QuadBgra32 {
	enum { kBytes = 4 };

	static void copy(byte *destination, const byte *p) {
		store32(destination, load32(p));
	}

	static uint32 mix(uint32 a, uint32 b) {
		return (a + b - ((b ^ a) & 0x1010100u)) >> 1;
	}

	static void average(const byte *p, int32 rowBytes, int32 quadrant, byte *destination) {
		uint32 value;
		switch (quadrant) {
		case 0:
			value = load32(p);
			break;
		case 1:
			value = mix(load32(p), load32(p + 4));
			break;
		case 2:
			value = mix(load32(p), load32(p + rowBytes));
			break;
		default: {
			const uint32 top = mix(load32(p), load32(p + 4));
			const uint32 bottom = mix(load32(p + rowBytes), load32(p + rowBytes + 4));
			const uint32 sum = top + bottom - ((top ^ bottom) & 0x1010100u);
			value = (sum >> 1) | (sum & 0x80000000u);
			break;
		}
		}

		store32(destination, value);
	}

	static void blend(int32 weightX, int32 weightY, const byte *p, int32 rowBytes, byte *destination) {
		const uint32 wx = (uint32)weightX;
		const uint32 wy = (uint32)weightY;
		const uint32 upper0 = load32(p);
		const uint32 upper1 = load32(p + 4);
		uint32 lower0 = 0;
		uint32 lower1 = 0;
		if (wy != 0) {
			lower0 = load32(p + rowBytes);
			lower1 = load32(p + rowBytes + 4);
		}

		// The channels two bytes apart are weighted together, the other two together, and then they
		// are put side by side.
		const uint32 upperOuter = (16 - wx) * (upper0 & 0xFF00FFu) + wx * (upper1 & 0xFF00FFu);
		const uint32 lowerOuter = (16 - wx) * (lower0 & 0xFF00FFu) + wx * (lower1 & 0xFF00FFu);
		const uint32 outer = ((16 - wy) * upperOuter + wy * lowerOuter + 8388736u) & 0xFF00FFFFu;
		const uint32 upperInner = wx * (upper1 & 0xFF00u) + (16 - wx) * (upper0 & 0xFF00u);
		const uint32 lowerInner = (16 - wx) * (lower0 & 0xFF00u) + wx * (lower1 & 0xFF00u);
		const uint32 inner = ((16 - wy) * upperInner + wy * lowerInner + 0x8000u) & 0xFF0000u;
		store32(destination, (outer | inner) >> 8);
	}
};

// The 32-bit layouts with the alpha byte first in memory: each pixel is halved before the sum.
struct QuadArgb32 {
	enum { kBytes = 4 };

	static void copy(byte *destination, const byte *p) {
		store32(destination, load32(p));
	}

	static uint32 mix(uint32 a, uint32 b) {
		return (a >> 1) + (b >> 1) - (((a ^ b) & 0x1010100u) >> 1);
	}

	static void average(const byte *p, int32 rowBytes, int32 quadrant, byte *destination) {
		uint32 value;
		switch (quadrant) {
		case 0:
			value = load32(p);
			break;
		case 1:
			value = mix(load32(p), load32(p + 4));
			break;
		case 2:
			value = mix(load32(p), load32(p + rowBytes));
			break;
		default:
			value = mix(mix(load32(p), load32(p + 4)), mix(load32(p + rowBytes), load32(p + rowBytes + 4)));
			break;
		}

		store32(destination, value);
	}

	static void blend(int32 weightX, int32 weightY, const byte *p, int32 rowBytes, byte *destination) {
		const uint32 wx = (uint32)weightX;
		const uint32 wy = (uint32)weightY;
		const uint32 upper0 = load32(p) >> 8;
		const uint32 upper1 = load32(p + 4) >> 8;
		uint32 lower0 = 0;
		uint32 lower1 = 0;
		if (wy != 0) {
			lower0 = load32(p + rowBytes) >> 8;
			lower1 = load32(p + rowBytes + 4) >> 8;
		}

		const uint32 upperOuter = wx * (upper1 & 0xFF00FFu) + (16 - wx) * (upper0 & 0xFF00FFu);
		const uint32 lowerOuter = wx * (lower1 & 0xFF00FFu) + (16 - wx) * (lower0 & 0xFF00FFu);
		const uint32 outer = ((16 - wy) * upperOuter + wy * lowerOuter + 8388736u) & 0xFF00FF00u;
		const uint32 upperInner = wx * (upper1 & 0xFF00u) + (16 - wx) * (upper0 & 0xFF00u);
		const uint32 lowerInner = wx * (lower1 & 0xFF00u) + (16 - wx) * (lower0 & 0xFF00u);
		const uint32 inner = (wy * lowerInner + (16 - wy) * upperInner + 0x8000u) & 0xFF0000u;
		store32(destination, outer | inner);
	}
};

struct Quad24 {
	enum { kBytes = 3 };

	static void copy(byte *destination, const byte *p) {
		destination[0] = p[0];
		destination[1] = p[1];
		destination[2] = p[2];
	}

	static void average(const byte *p, int32 rowBytes, int32 quadrant, byte *destination) {
		switch (quadrant) {
		case 0:
			copy(destination, p);
			break;
		case 1:
			destination[0] = (byte)((p[0] + p[3]) >> 1);
			destination[1] = (byte)((p[1] + p[4]) >> 1);
			destination[2] = (byte)((p[5] + p[2]) >> 1);
			break;
		case 2:
			destination[0] = (byte)((p[0] + p[rowBytes]) >> 1);
			destination[1] = (byte)((p[1] + p[rowBytes + 1]) >> 1);
			destination[2] = (byte)((p[2] + p[rowBytes + 2]) >> 1);
			break;
		default:
			destination[0] = (byte)((p[0] + p[rowBytes] + p[rowBytes + 3] + p[3]) >> 2);
			destination[1] = (byte)((p[1] + p[rowBytes + 1] + p[4] + p[rowBytes + 4]) >> 2);
			destination[2] = (byte)((p[5] + p[rowBytes + 5] + p[2] + p[rowBytes + 2]) >> 2);
			break;
		}
	}

	static void blend(int32 weightX, int32 weightY, const byte *p, int32 rowBytes, byte *destination) {
		const uint32 wx = (uint32)weightX;
		const uint32 wy = (uint32)weightY;
		const byte *q = p + rowBytes;
		if (wy == 0) {
			destination[0] = (byte)((16 * ((16 - wx) * p[0] + wx * p[3]) + 128) >> 8);
			destination[1] = (byte)((16 * ((16 - wx) * p[1] + wx * p[4]) + 128) >> 8);
			destination[2] = (byte)((16 * ((16 - wx) * p[2] + wx * p[5]) + 128) >> 8);
			return;
		}

		destination[0] = (byte)((wy * ((16 - wx) * q[0] + wx * q[3]) + (16 - wy) * ((16 - wx) * p[0] + wx * p[3]) + 128) >> 8);
		destination[1] = (byte)(((16 - wy) * ((16 - wx) * p[1] + wx * p[4]) + wy * ((16 - wx) * q[1] + wx * q[4]) + 128) >> 8);
		destination[2] = (byte)((wy * ((16 - wx) * q[2] + wx * q[5]) + (16 - wy) * ((16 - wx) * p[2] + wx * p[5]) + 128) >> 8);
	}
};

template<class Pixel, int Level>
inline void samplePixel(const byte *p, int32 rowBytes, int32 quadrant, int32 weightX, int32 weightY, byte *destination) {
	if (Level == kLevelNearest)
		Pixel::copy(destination, p);
	else if (Level == kLevelAverage)
		Pixel::average(p, rowBytes, quadrant, destination);
	else
		Pixel::blend(weightX, weightY, p, rowBytes, destination);
}

// Draw the spans of a row: a pixel is at (x >> 18, y >> 18) in the canvas, and the bits below those
// pick the quadrant or the weights.
template<class Pixel, int Level>
void perspectiveRow(const QuadRow &row, const byte *canvas, int32 canvasRowBytes, byte *destination) {
	const QuadSpan *span = row.spans;
	for (int part = 0; part < 2; part++) {
		const intptr columnOffset = (intptr)Pixel::kBytes * row.columnOffset[part];
		for (int32 n = row.spanCount[part]; n > 0; n--, span++) {
			uint32 x = (uint32)span->x;
			uint32 dx = (uint32)span->dx;
			const uint32 ddx = (uint32)span->ddx;
			uint32 y = (uint32)span->y;
			uint32 dy = (uint32)span->dy;
			const uint32 ddy = (uint32)span->ddy;

			for (int32 count = span->count; count > 0; count--) {
				const byte *pixel = canvas + columnOffset + (intptr)Pixel::kBytes * ((int32)x >> 18) + (intptr)canvasRowBytes * ((int32)y >> 18);
				const int32 quadrant = (int32)(((x >> 17) & 1) | (2 * ((y >> 17) & 1)));
				samplePixel<Pixel, Level>(pixel, canvasRowBytes, quadrant, (int32)((x >> 14) & 15), (int32)((y >> 14) & 15), destination);

				x += dx;
				dx += ddx;
				y += dy;
				dy += ddy;
				destination += Pixel::kBytes;
			}
		}
	}
}

// Draw a row whose pixels are a step apart in the canvas, in 16.16: the first ones, then those
// after the pan wrapped.
template<class Pixel, int Level>
void linearRow(const LinearRow &row, const byte *canvas, int32 canvasRowBytes, byte *destination) {
	const byte *line = canvas + (intptr)canvasRowBytes * (row.y >> 16);
	const int32 weightY = (row.y >> 12) & 15;
	const int32 quadrantY = ((row.y >> 15) & 1) << 1;
	uint32 x = (uint32)row.x;

	for (int part = 0; part < 2; part++) {
		const byte *source = (part == 0 ? line : line - (intptr)Pixel::kBytes * row.canvasWidth) + (intptr)Pixel::kBytes * row.columnOffset[part];
		for (uint32 count = part == 0 ? row.firstLength : row.secondLength; count != 0; count--) {
			const byte *pixel = source + (intptr)Pixel::kBytes * ((int32)x >> 16);
			samplePixel<Pixel, Level>(pixel, canvasRowBytes, quadrantY | (int32)((x >> 15) & 1), (int32)((x >> 12) & 15), weightY, destination);

			x += row.dx;
			destination += Pixel::kBytes;
		}
	}
}

template<class Pixel>
const QuadKernels *quadSet() {
	static const QuadKernels set = {
		Pixel::kBytes,
		{perspectiveRow<Pixel, kLevelNearest>, perspectiveRow<Pixel, kLevelAverage>, perspectiveRow<Pixel, kLevelBlend>},
		{linearRow<Pixel, kLevelNearest>, linearRow<Pixel, kLevelAverage>, linearRow<Pixel, kLevelBlend>},
		Pixel::blend,
		Pixel::average};
	return &set;
}

// An indexed picture is copied at every quality.
const QuadKernels *quadSetIndexed() {
	static const QuadKernels set = {
		1,
		{perspectiveRow<Quad8, kLevelNearest>, perspectiveRow<Quad8, kLevelNearest>, perspectiveRow<Quad8, kLevelNearest>},
		{linearRow<Quad8, kLevelNearest>, linearRow<Quad8, kLevelNearest>, linearRow<Quad8, kLevelNearest>},
		Quad8::blend,
		Quad8::average};
	return &set;
}

} // End of anonymous namespace

const ColumnKernels *columnKernels(PixelKind kind) {
	switch (kind) {
	case kPixelIndexed8:
		return ColumnLoops<Column8>::kernels();
	case kPixelRgb555Be:
		return ColumnLoops<ColumnRaw16>::kernels();
	case kPixelRgb555Le:
		return ColumnLoops<ColumnLe555>::kernels();
	case kPixelRgb565Le:
		return ColumnLoops<ColumnLe565>::kernels();
	case kPixelRgb24:
	case kPixelBgr24:
		return ColumnLoops<Column24>::kernels();
	case kPixelArgb32:
	case kPixelAbgr32:
	case kPixelBgra32:
	case kPixelRgba32:
		return ColumnLoops<Column32>::kernels();
	default:
		return nullptr;
	}
}

const QuadKernels *quadKernels(PixelKind kind) {
	switch (kind) {
	case kPixelIndexed8:
		return quadSetIndexed();
	case kPixelRgb555Be:
		return quadSet<QuadRaw555>();
	case kPixelRgb555Le:
		return quadSet<QuadLe555>();
	case kPixelRgb565Be:
		return quadSet<QuadBe565>();
	case kPixelRgb565Le:
		return quadSet<QuadLe565>();
	case kPixelRgb24:
	case kPixelBgr24:
		return quadSet<Quad24>();
	case kPixelArgb32:
	case kPixelAbgr32:
		return quadSet<QuadArgb32>();
	case kPixelBgra32:
	case kPixelRgba32:
		return quadSet<QuadBgra32>();
	default:
		return nullptr;
	}
}

int32 multiplyDivide16(int32 number, int32 numerator) {
	const int64 product = (int64)number * (int64)numerator;
	const bool sameSign = (number < 0 && numerator < 0) || (number >= 0 && numerator >= 0);
	const int64 result = sameSign ? (product + 0x8000) / 0x10000 : (product - 0x8000) / 0x10000;

	if (result > 2147483647 || result < -2147483647)
		return -1;

	return (int32)result;
}

} // End of namespace QuickTimeVr

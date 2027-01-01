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

#include "video/quicktime/vr/legacy_blit.h"

#include "common/endian.h"

namespace QuickTimeVr {

namespace {

// Three 8-bit channels in a 32-bit word with the lowest bit of the two upper ones cleared: the sum
// of two such words shifted down by one is the average of the channels.
const uint32 kAverageMask24 = 0x00FEFEFFu;

// The channels of the two 16-bit layouts that sit in the low half of a word and the one that sits
// in the high half, so that a sum of two pixels does not carry from one channel into another.
const uint32 kAverageMask555 = 0x03E07C1Fu;
const uint32 kAverageMask565 = 0x07E0F81Fu;

inline uint32 swapHalves(uint32 value) {
	return (value << 16) | (value >> 16);
}

// The pixel at a position of a 16-bit line and the one after it, as the two halves of a word.
inline uint32 loadPair16(const byte *line, uint32 position) {
	return READ_LE_UINT32(line + 2 * (position >> 10));
}

inline uint32 loadPixel24(const byte *line, uint32 position) {
	return READ_LE_UINT32(line + 3 * (position >> 10));
}

inline uint32 average24(uint32 first, uint32 second) {
	return ((first & kAverageMask24) + (second & kAverageMask24)) >> 1;
}

// The average of the two pixels that are the halves of a word.
template<uint32 Mask>
inline uint16 averagePair16(uint32 pair) {
	uint32 result = (((pair & Mask) + (swapHalves(pair) & Mask)) >> 1) & Mask;
	result |= result >> 16;
	return (uint16)result;
}

// The loops of the narrow and twin copies work on groups of four pixels and then on the rest. The
// groups run at least once, so a count below four writes a whole group.
template<class Writer>
inline void runGroups(uint32 count, Writer &writer) {
	int32 groups = (int32)(count >> 2);

	do {
		writer.next();
		writer.next();
		writer.next();
		writer.next();
		--groups;
	} while (groups > 0);

	for (uint32 rest = count & 3; rest != 0; --rest)
		writer.next();
}

void wide24(int32 count, const byte *source, uint32 position, int32 step, byte *destination, int32 stride) {
	do {
		uint32 pixel = loadPixel24(source, position);
		if (position & 0x200)
			pixel = average24(pixel, READ_LE_UINT32(source + 3 * (position >> 10) + 3));

		WRITE_LE_UINT32(destination, pixel);
		destination += stride;
		position += (uint32)step;
		--count;
	} while (count > 0);
}

// The pixels of the two lines are averaged whatever the position says.
void edge24(int32 count, const byte *sourceA, const byte *sourceB, uint32 position, int32 step, byte *destination, int32 stride) {
	do {
		uint32 first = loadPixel24(sourceA, position);
		uint32 second = loadPixel24(sourceB, position);

		WRITE_LE_UINT32(destination, average24(first, second));
		destination += stride;
		position += (uint32)step;
		--count;
	} while (count > 0);
}

struct Narrow24Writer {
	const byte *source;
	uint32 position;
	int32 step;
	byte *destination;
	int32 stride;

	void next() {
		WRITE_LE_UINT32(destination, loadPixel24(source, position));
		position += (uint32)step;
		destination += stride;
	}
};

void narrow24(uint32 count, const byte *source, uint32 position, int32 step, byte *destination, int32 stride) {
	Narrow24Writer writer = {source, position, step, destination, stride};
	runGroups(count, writer);
}

struct Twin24Writer {
	const byte *sourceA;
	const byte *sourceB;
	uint32 position;
	int32 step;
	byte *destination;
	int32 stride;

	void next() {
		WRITE_LE_UINT32(destination, loadPixel24(sourceA, position));
		WRITE_LE_UINT32(destination + 3, loadPixel24(sourceB, position));
		position += (uint32)step;
		destination += stride;
	}
};

void twin24(uint32 count, const byte *sourceA, const byte *sourceB, uint32 position, int32 step, byte *destination, int32 stride) {
	Twin24Writer writer = {sourceA, sourceB, position, step, destination, stride};
	runGroups(count, writer);
}

template<uint32 Mask>
void wide16(int32 count, const byte *source, uint32 position, int32 step, byte *destination, int32 stride) {
	do {
		uint32 pair = loadPair16(source, position);
		uint16 pixel = (uint16)pair;
		if (position & 0x200)
			pixel = averagePair16<Mask>(pair);

		WRITE_LE_UINT16(destination, pixel);
		destination += stride;
		position += (uint32)step;
		--count;
	} while (count > 0);
}

// With the half bit set the four pixels around the position are averaged; without it the pixel of
// each line.
template<uint32 Mask>
void edge16(int32 count, const byte *sourceA, const byte *sourceB, uint32 position, int32 step, byte *destination, int32 stride) {
	do {
		uint32 result;

		if (position & 0x200) {
			uint32 firstPair = loadPair16(sourceA, position);
			uint32 secondPair = loadPair16(sourceB, position);
			result = ((firstPair & Mask) + (swapHalves(firstPair) & Mask) + (secondPair & Mask) + (swapHalves(secondPair) & Mask)) >> 2;
		} else {
			uint32 index = position >> 10;
			uint32 pair = ((uint32)READ_LE_UINT16(sourceA + 2 * index) << 16) | READ_LE_UINT16(sourceB + 2 * index);
			result = ((pair & Mask) + (swapHalves(pair) & Mask)) >> 1;
		}

		result &= Mask;
		result |= result >> 16;
		WRITE_LE_UINT16(destination, (uint16)result);
		destination += stride;
		position += (uint32)step;
		--count;
	} while (count > 0);
}

struct Narrow16Writer {
	const byte *source;
	uint32 position;
	int32 step;
	byte *destination;
	int32 stride;

	void next() {
		WRITE_LE_UINT16(destination, READ_LE_UINT16(source + 2 * (position >> 10)));
		position += (uint32)step;
		destination += stride;
	}
};

void narrow16(uint32 count, const byte *source, uint32 position, int32 step, byte *destination, int32 stride) {
	Narrow16Writer writer = {source, position, step, destination, stride};
	runGroups(count, writer);
}

struct Twin16Writer {
	const byte *sourceA;
	const byte *sourceB;
	uint32 position;
	int32 step;
	byte *destination;
	int32 stride;

	void next() {
		uint32 index = position >> 10;
		WRITE_LE_UINT32(destination, ((uint32)READ_LE_UINT16(sourceB + 2 * index) << 16) | READ_LE_UINT16(sourceA + 2 * index));
		position += (uint32)step;
		destination += stride;
	}
};

void twin16(uint32 count, const byte *sourceA, const byte *sourceB, uint32 position, int32 step, byte *destination, int32 stride) {
	Twin16Writer writer = {sourceA, sourceB, position, step, destination, stride};
	runGroups(count, writer);
}

const LegacyBlits kBlits555 = {wide16<kAverageMask555>, narrow16, edge16<kAverageMask555>, twin16};
const LegacyBlits kBlits565 = {wide16<kAverageMask565>, narrow16, edge16<kAverageMask565>, twin16};
const LegacyBlits kBlits24 = {wide24, narrow24, edge24, twin24};

} // End of anonymous namespace

bool legacyBlitFits(int bytesPerPixel, int64 offset, int64 size, int64 count, uint32 position, int32 step) {
	// A loop works on groups of four pixels and always writes the first group.
	int64 pixels = count < 4 ? 4 : count;
	int64 first = (int64)position;
	int64 last = first + (pixels - 1) * (int64)step;
	int64 low = first < last ? first : last;
	int64 high = first < last ? last : first;

	// The shift rounds towards minus infinity, as the position of a pixel does.
	int64 lowPixel = low >> 10;
	int64 highPixel = (high >> 10) + 2;

	return offset + lowPixel * bytesPerPixel >= 0 && offset + (highPixel + 1) * bytesPerPixel + 4 <= size;
}

const LegacyBlits &legacyBlits(LegacyLayout layout) {
	switch (layout) {
	case kLegacyLayout555:
		return kBlits555;
	case kLegacyLayout565:
		return kBlits565;
	default:
		return kBlits24;
	}
}

} // End of namespace QuickTimeVr

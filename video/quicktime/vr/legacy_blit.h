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

#ifndef VIDEO_QUICKTIME_VR_LEGACY_BLIT_H
#define VIDEO_QUICKTIME_VR_LEGACY_BLIT_H

#include "common/scummsys.h"

/**
 * @file
 * The copy loops of the panorama player of the first file format.
 *
 * The player keeps its pictures as bytes of an x86 machine: 16-bit words are
 * little endian whatever the host is, and a 24-bit pixel is three bytes. Every
 * loop walks one line of the source with a 10 bit fraction: the pixel of a
 * position is the source pixel at position >> 10, and bit 9 of the position
 * (the half) asks for the average of that pixel and the next one.
 *
 * The loops of 24-bit pictures work on four bytes at a time for a pixel of
 * three bytes. The fourth byte lands in the next pixel, which the following
 * pixel overwrites; behind the last pixel of a row it lands in the next row
 * or in the end of the buffer. The buffers that the player makes have the room
 * for that.
 */

namespace QuickTimeVr {

/** The layouts of the pictures that the player keeps. */
enum LegacyLayout {
	kLegacyLayout555,   // 16-bit words 0RRRRRGGGGGBBBBB.
	kLegacyLayout565,   // 16-bit words RRRRRGGGGGGBBBBB.
	kLegacyLayout24     // Three bytes for a pixel.
};

inline int legacyBytesPerPixel(LegacyLayout layout) {
	return layout == kLegacyLayout24 ? 3 : 2;
}

/**
 * Copy a line, averaging the pixel with the next one where the position asks
 * for it.
 *
 * @param count       How many pixels to write; at least one is written.
 * @param source      The first pixel of the line to read.
 * @param position    The position in the line, in 1/1024 of a pixel.
 * @param step        What the position grows by for each pixel written.
 * @param destination The first pixel to write.
 * @param stride      The distance in bytes between two pixels written.
 */
typedef void (*LegacyWideBlit)(int32 count, const byte *source, uint32 position, int32 step, byte *destination, int32 stride);

/**
 * Copy a line without averaging.
 *
 * The loop works on groups of four pixels and then on the rest, so that a count
 * below four still writes a group.
 */
typedef void (*LegacyNarrowBlit)(uint32 count, const byte *source, uint32 position, int32 step, byte *destination, int32 stride);

/**
 * Copy a line, averaging the pixels of two lines that lie one over the other,
 * and the pixel and its neighbour of both lines where the position asks for it.
 */
typedef void (*LegacyEdgeBlit)(int32 count, const byte *sourceA, const byte *sourceB, uint32 position, int32 step, byte *destination, int32 stride);

/**
 * Copy the pixels of two lines side by side: the pixel of the first line, and
 * after it the pixel of the second line, in a row of the destination.
 */
typedef void (*LegacyTwinBlit)(uint32 count, const byte *sourceA, const byte *sourceB, uint32 position, int32 step, byte *destination, int32 stride);

struct LegacyBlits {
	LegacyWideBlit wide;
	LegacyNarrowBlit narrow;
	LegacyEdgeBlit edge;
	LegacyTwinBlit twin;
};

const LegacyBlits &legacyBlits(LegacyLayout layout);

/**
 * Whether a copy loop that walks a line stays inside a buffer: every pixel it
 * reads, the neighbour that it averages with and the bytes that a pixel of
 * three bytes is read with included. The loops themselves do not look, as the
 * original did not; the player asks first, so that a damaged movie cannot
 * make it read what is not there.
 *
 * @param offset         Where the line starts in the buffer.
 * @param size           The bytes of the buffer.
 * @param count          How many pixels are written.
 * @param position       The position in the line, in 1/1024 of a pixel.
 * @param step           What the position grows by for each pixel written.
 */
bool legacyBlitFits(int bytesPerPixel, int64 offset, int64 size, int64 count, uint32 position, int32 step);

} // End of namespace QuickTimeVr

#endif

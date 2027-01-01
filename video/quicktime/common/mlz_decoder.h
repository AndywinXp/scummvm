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

#ifndef VIDEO_QUICKTIME_COMMON_MLZ_DECODER_H
#define VIDEO_QUICKTIME_COMMON_MLZ_DECODER_H

#include "common/scummsys.h"

namespace QuickTime {

/**
 * The decoder of the Apple data decompressor ('adec'), which expands the
 * movie headers that a 'cmov' atom stores with that compressor.
 *
 * The stream is a sequence of packets and ends when the output is full:
 *
 * - 1xxxxxxx: the next xxxxxxx + 1 bytes are copied to the output.
 * - 01xxxxxx, d1, d0: copy xxxxxx + 4 bytes that start (d1 d0) + 1 bytes
 *   before the end of the output, with d1 d0 a big endian 16 bit number.
 * - 00xxxxdd, d0: copy xxxx + 3 bytes that start (dd d0) + 1 bytes before
 *   the end of the output; the control byte holds the two high bits of
 *   the distance in its low bits.
 *
 * A copy may overlap its own output, which repeats the bytes of the distance.
 */
class MlzDecoder {
public:
	/**
	 * Expand a stream.
	 *
	 * @param source           the packets
	 * @param sourceSize       size of source in bytes
	 * @param destination      receives the expanded bytes
	 * @param destinationSize  the number of bytes that the stream expands to
	 * @return false when the stream ends before it filled the output, a packet
	 *         would go past the end of the output or a copy starts before the
	 *         first byte of the output.
	 */
	static bool decompress(const byte *source, uint32 sourceSize, byte *destination, uint32 destinationSize);

	/**
	 * The largest number of bytes that one byte of a stream can produce, which
	 * bounds the size a stream of a given length may expand to.
	 */
	static const uint32 kMaxExpansion = 67;
};

} // End of namespace QuickTime

#endif

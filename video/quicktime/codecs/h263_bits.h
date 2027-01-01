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

#ifndef VIDEO_QUICKTIME_CODECS_H263_BITS_H
#define VIDEO_QUICKTIME_CODECS_H263_BITS_H

#include "common/scummsys.h"

namespace QuickTime {

/**
 * Reads the bits of an H.263 stream, the most significant bit of a byte first.
 *
 * The stream ends where its data ends: what is read after that is zero bits.
 * The position can go back, which the decoder needs to look for the start of a
 * group of blocks and to read a code again.
 */
class H263Bits {
public:
	H263Bits() : _data(nullptr), _size(0), _position(0) {}

	/**
	 * Starts reading a stream.
	 *
	 * @param data  The bytes; they stay with the caller.
	 */
	void reset(const byte *data, uint32 size) {
		_data = data;
		_size = size;
		_position = 0;
	}

	/** The number of the bit to be read next. */
	uint32 position() const { return _position; }

	/** The bits of the whole words that hold the stream. */
	uint32 limit() const { return ((_size + 3) & ~3u) * 8; }

	bool atEnd() const { return _position >= limit(); }

	/**
	 * The next bits, without reading them.
	 *
	 * @param count  1 to 24 bits.
	 */
	uint32 peek(uint count) const {
		const uint32 byteIndex = _position >> 3;
		// four bytes cover 24 bits at any bit offset of the first one
		uint32 window = 0;
		for (uint i = 0; i < 4; i++)
			window = (window << 8) | byteAt(byteIndex + i);

		const uint shift = 32 - (_position & 7) - count;
		return (window >> shift) & ((1u << count) - 1);
	}

	/** Reads up to 24 bits. */
	uint32 get(uint count) {
		const uint32 value = peek(count);
		_position += count;
		return value;
	}

	uint32 getBit() { return get(1); }

	void skip(uint count) { _position += count; }

	/** Goes back by a number of bits, but not before the start. */
	void unget(uint count) { _position = count > _position ? 0 : _position - count; }

	/**
	 * The bits that are left before the next byte boundary, 0 when the position
	 * is on one.
	 */
	uint bitsToByte() const { return (8 - (_position & 7)) & 7; }

private:
	byte byteAt(uint32 index) const { return index < _size ? _data[index] : 0; }

	const byte *_data;
	uint32 _size;
	uint32 _position;
};

} // End of namespace QuickTime

#endif

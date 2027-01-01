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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_MP3_BITS_H
#define VIDEO_QUICKTIME_MODERN_SOUND_MP3_BITS_H

#include "common/scummsys.h"

namespace QuickTimeModern {

/**
 * A ring of bytes that is filled with whole bytes and read bit by bit.
 *
 * The size of the ring is a power of two, so every position wraps with a mask.
 * The counter of the bits read is kept apart from the position: the decoder
 * clears it where it starts to count and gives bits back when it looks ahead.
 */
class Mp3BitRing {
public:
	enum {
		kMaxSize = 1 << 16
	};

	/**
	 * @param buffer  The bytes of the ring, as many as the size says.
	 * @param size    The least size wanted; the ring takes the next power of two,
	 *                up to 65536.
	 */
	void setup(byte *buffer, int size);

	void reset();

	/** The bits that were written and not read yet. */
	int bitsAvailable() const { return _bitsAvailable; }

	/** The bits read since the counter was cleared, or given back. */
	int bitsRead() const { return _bitsRead; }

	void clearBitsRead() { _bitsRead = 0; }

	/** The bytes that can still be written. */
	int freeBytes() const { return (_bitSize - _bitsAvailable) / 8; }

	/** Read up to 16 bits. */
	int readBits(uint count);

	/** Read 32 bits, the first 16 being the high ones. */
	int readBits32();

	/**
	 * Move the read position: past bits that are not wanted when the count is
	 * positive, back to bits that were read when it is negative.
	 */
	void skipBits(int count) {
		_bitsRead += count;
		_bitsAvailable -= count;
		_readBitPosition = (_readBitPosition + count) & (_bitSize - 1);
	}

	/** Write bytes; as many as fit in the free room are taken. */
	int writeBytes(const byte *bytes, int count);

	/** Take bytes from another ring, reading them bit by bit there. */
	int moveBytesFrom(Mp3BitRing &from, int count);

private:
	byte *_buffer;
	int _byteSize;
	int _bitSize;
	int _bitsAvailable;
	int _writeBytePosition;
	int _bitsRead;
	int _readBitPosition;
};

} // End of namespace QuickTimeModern

#endif

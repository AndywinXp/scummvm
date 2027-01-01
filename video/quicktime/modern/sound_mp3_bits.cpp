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

#include "video/quicktime/modern/sound_mp3_bits.h"

namespace QuickTimeModern {

void Mp3BitRing::setup(byte *buffer, int size) {
	int shift = 0;
	while (shift < 16 && (1 << shift) < size)
		shift++;

	_buffer = buffer;
	_byteSize = 1 << shift;
	_bitSize = 8 * _byteSize;
	reset();
}

void Mp3BitRing::reset() {
	_bitsAvailable = 0;
	_writeBytePosition = 0;
	_bitsRead = 0;
	_readBitPosition = 0;
}

int Mp3BitRing::readBits(uint count) {
	const int bitPosition = _readBitPosition;
	const uint pairIndex = ((uint)(bitPosition >> 3)) & 0xFFFFFFFEu;
	const uint bitInPair = (uint)bitPosition & 0xFu;
	uint field = (((uint)_buffer[pairIndex] << 8) | _buffer[pairIndex + 1]) << bitInPair;

	// The field spills over into the next pair of bytes
	if (count > 16 - bitInPair) {
		const uint nextPairIndex = (pairIndex + 2) & (uint)(_byteSize - 1);
		const uint nextPair = ((uint)_buffer[nextPairIndex] << 8) | _buffer[nextPairIndex + 1];
		field |= (nextPair >> (16 - bitInPair)) & 0xFFFFu;
	}

	_readBitPosition = (_bitSize - 1) & (int)(count + (uint)bitPosition);
	_bitsRead += (int)count;
	_bitsAvailable -= (int)count;
	return (int)((field & 0xFFFFu) >> (16 - count));
}

int Mp3BitRing::readBits32() {
	const int high = readBits(16) << 16;
	const int low = readBits(16);
	return high | low;
}

int Mp3BitRing::writeBytes(const byte *bytes, int count) {
	int remaining = count;
	int written = 0;
	if (freeBytes() < count)
		remaining = freeBytes();

	while (remaining > 0) {
		int piece = _byteSize - _writeBytePosition;
		if (piece > remaining)
			piece = remaining;

		for (int i = 0; i < piece; i++)
			_buffer[_writeBytePosition + i] = bytes[i];

		written += piece;
		_bitsAvailable += 8 * piece;
		remaining -= piece;
		bytes += piece;
		_writeBytePosition = (_byteSize - 1) & (piece + _writeBytePosition);
	}

	return written;
}

int Mp3BitRing::moveBytesFrom(Mp3BitRing &from, int count) {
	int remaining = count;
	int moved = 0;
	const int fromBytes = from._bitsAvailable / 8;
	if (count >= fromBytes)
		remaining = fromBytes;

	if (freeBytes() < remaining)
		remaining = freeBytes();

	while (remaining > 0) {
		int piece = _byteSize - _writeBytePosition;
		if (piece > remaining)
			piece = remaining;

		for (int i = 0; i < piece; i++)
			_buffer[_writeBytePosition + i] = (byte)from.readBits(8);

		moved += piece;
		remaining -= piece;
		_bitsAvailable += 8 * piece;
		_writeBytePosition = (_byteSize - 1) & (piece + _writeBytePosition);
	}

	return moved;
}

} // End of namespace QuickTimeModern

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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_QDMC_BITS_H
#define VIDEO_QUICKTIME_MODERN_SOUND_QDMC_BITS_H

#include "common/array.h"
#include "common/endian.h"

namespace QuickTimeModern {

/**
 * Reads the bits of a packet: the data is taken as little endian words of 16
 * bits, and the bits of a word are read from the lowest one up. What lies past
 * the end of the data reads as zero.
 */
class QdmcBitReader {
public:
	QdmcBitReader() : _data(nullptr), _size(0), _next(0), _buffer(0), _count(0) {}

	void start(const byte *data, uint32 size) {
		_data = data;
		_size = size;
		_next = 0;
		_buffer = 0;
		_count = 0;
	}

	/** Read up to 16 bits. */
	uint32 read(int bits) {
		if (_count < 16) {
			_buffer |= word() << _count;
			_count += 16;
		}

		const uint32 value = _buffer & ((1u << bits) - 1);
		_buffer >>= bits;
		_count -= bits;
		return value;
	}

private:
	const byte *_data;
	uint32 _size;
	uint32 _next;
	uint32 _buffer;
	int _count;

	uint32 word() {
		const uint32 at = 2 * _next++;
		if (at + 1 < _size)
			return READ_LE_UINT16(_data + at);

		return at < _size ? _data[at] : 0;
	}
};

/**
 * A Huffman code of the packets. The code is made from the weights of the
 * symbols: the two lightest are joined again and again, the lighter taking the
 * bit 1. The first bit that is read is the one nearest the root.
 */
class QdmcHuffman {
public:
	/**
	 * @param weights  The weights of the symbols 1 to count; the symbol 0 is the escape and weighs
	 *                 1.
	 */
	void build(const uint16 *weights, uint count);

	/**
	 * Read a symbol; a symbol above 0 stands for the value one less, 0 for a
	 * value that follows in the bits.
	 */
	uint readSymbol(QdmcBitReader &bits) const;

	/**
	 * Read a number: the symbol less one, or after the escape a length of
	 * 1 to 8 bits and then that many bits.
	 */
	int readValue(QdmcBitReader &bits) const;

	/**
	 * Read a number that is followed by more bits, as many as a quarter of it:
	 * the sum of them and the base of the number.
	 */
	int readExtended(QdmcBitReader &bits) const;

private:
	struct Node {
		int16 child[2];
		int symbol;     // -1 for a node that has children
	};

	Common::Array<Node> _nodes;
};

} // End of namespace QuickTimeModern

#endif

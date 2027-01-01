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

#ifndef VIDEO_QUICKTIME_CODECS_SVQ3_BITREADER_H
#define VIDEO_QUICKTIME_CODECS_SVQ3_BITREADER_H

#include "common/endian.h"
#include "common/scummsys.h"

namespace QuickTime {

/**
 * Reads the bits of a Sorenson Video 3 stream, most significant bit first.
 *
 * Bits past the end read as zeros and set the overrun flag, so a damaged
 * stream never makes the reader leave its buffer. A caller that loops over
 * codes checks overrun() once per unit of work.
 *
 * Besides plain bit fields the stream uses interleaved Exp-Golomb codes. A code
 * is a sequence of pairs: a stop bit that is 1 for the last pair, and for the
 * others a stop bit of 0 followed by a data bit. The value is the number made
 * of a leading 1 and the data bits, minus one: "1" is 0, "001" is 1, "011" is
 * 2, "00001" is 3.
 */
class Svq3BitReader {
public:
	Svq3BitReader() : _data(nullptr), _bits(0), _pos(0), _overrun(false) {}

	/**
	 * Starts reading a buffer.
	 *
	 * @param data   The bytes. They are not copied.
	 */
	void reset(const byte *data, uint32 bytes) {
		_data = data;
		_bits = bytes * 8;
		_pos = 0;
		_overrun = false;
	}

	/** The position of the next bit. */
	uint32 position() const { return _pos; }

	/** The number of bits of the buffer. */
	uint32 size() const { return _bits; }

	/** Whether a read went beyond the end of the buffer. */
	bool overrun() const { return _overrun; }

	/** The bits that are left, 0 after an overrun. */
	uint32 bitsLeft() const { return _pos < _bits ? _bits - _pos : 0; }

	/**
	 * Looks at the next bits without consuming them.
	 *
	 * @param count  1 to 32.
	 */
	uint32 peekBits(uint count) const {
		const uint32 first = _pos >> 3;
		const uint32 bytes = _bits >> 3;
		uint64 window;
		if (first + 8 <= bytes) {
			window = READ_BE_UINT64(_data + first);
		} else {
			window = 0;
			for (uint32 i = 0; i < 8; i++)
				window = (window << 8) | (first + i < bytes ? _data[first + i] : 0);
		}

		return (uint32)((window << (_pos & 7)) >> (64 - count));
	}

	/**
	 * Reads a bit field.
	 *
	 * @param count  0 to 32.
	 */
	uint32 readBits(uint count) {
		if (count == 0)
			return 0;

		const uint32 value = peekBits(count);
		skipBits(count);
		return value;
	}

	uint32 readBit() { return readBits(1); }

	void skipBits(uint count) {
		_pos += count;
		if (_pos > _bits)
			_overrun = true;
	}

	void alignToByte() { skipBits((8 - (_pos & 7)) & 7); }

	/**
	 * Reads an interleaved Exp-Golomb code.
	 *
	 * A code that is not finished in the next 31 bits is a damaged stream: the
	 * reader goes to the end of the buffer and answers 0.
	 */
	uint32 readCode() {
		const uint32 window = peekBits(32);
		if (window & 0x80000000u) {
			skipBits(1);
			return 0;
		}

		uint32 value = 1;
		uint length = 0;
		for (;;) {
			if (length > 29) {
				_pos = _bits;
				_overrun = true;
				return 0;
			}

			if ((window >> (31 - length)) & 1) {
				length++;
				break;
			}

			value = (value << 1) | ((window >> (30 - length)) & 1);
			length += 2;
		}

		skipBits(length);
		return value - 1;
	}

	/**
	 * Reads a signed number: codes 1, 2, 3, 4 stand for 1, -1, 2, -2.
	 */
	int32 readSignedCode() {
		const uint32 code = readCode();
		return (code & 1) ? (int32)((code + 1) >> 1) : -(int32)(code >> 1);
	}

private:
	const byte *_data;
	uint32 _bits;
	uint32 _pos;
	bool _overrun;
};

} // End of namespace QuickTime

#endif

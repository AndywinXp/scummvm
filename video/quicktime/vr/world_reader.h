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

#ifndef VIDEO_QUICKTIME_VR_WORLD_READER_H
#define VIDEO_QUICKTIME_VR_WORLD_READER_H

#include "common/endian.h"
#include "common/scummsys.h"

namespace QuickTimeVr {

/**
 * Reads the big endian fields of a record that lies in memory.
 *
 * A read that would pass the end of the record answers 0 and leaves the
 * reader marked as bad, so that a loader can read a whole record and look
 * once whether it was all there.
 */
class RecordReader {
public:
	RecordReader(const byte *data, uint32 size) : _data(data), _size(size), _position(0), _bad(false) {}

	/** Whether a read went past the end of the record. */
	bool bad() const { return _bad; }

	uint32 position() const { return _position; }
	uint32 remaining() const { return _size - _position; }

	/** Go to a place of the record, counted from its start. */
	void seek(uint32 position) {
		if (position > _size) {
			_position = _size;
			_bad = true;
			return;
		}

		_position = position;
	}

	void skip(uint32 count) {
		if (count > remaining()) {
			_position = _size;
			_bad = true;
			return;
		}

		_position += count;
	}

	uint8 u8() {
		if (!take(1))
			return 0;

		return _data[_position - 1];
	}

	uint16 u16() {
		if (!take(2))
			return 0;

		return READ_BE_UINT16(_data + _position - 2);
	}

	int16 i16() { return (int16)u16(); }

	uint32 u32() {
		if (!take(4))
			return 0;

		return READ_BE_UINT32(_data + _position - 4);
	}

	int32 i32() { return (int32)u32(); }

	float f32() {
		if (!take(4))
			return 0.0f;

		return READ_BE_FLOAT32(_data + _position - 4);
	}

private:
	bool take(uint32 count) {
		if (count > remaining()) {
			_position = _size;
			_bad = true;
			return false;
		}

		_position += count;
		return true;
	}

	const byte *_data;
	uint32 _size;
	uint32 _position;
	bool _bad;
};

} // End of namespace QuickTimeVr

#endif

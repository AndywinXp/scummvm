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


#include "video/quicktime/modern/codec_rle.h"

#include "common/endian.h"

#include "video/quicktime/modern/indexed.h"

namespace QuickTimeModern {

namespace {

// The variant of the lookup of the 4 by 4 pattern: the row of the pattern and the column of the
// memory.
const byte kPattern4x4[4][4] = {
	{0, 1, 2, 3},
	{3, 0, 1, 2},
	{1, 2, 3, 0},
	{2, 3, 0, 1}
};

// The bytes of a sample in order; what lies beyond its end reads as zeros, which end every row and
// the sample.
class Source {
public:
	Source(const byte *data, uint32 size, uint32 position) : _data(data), _size(size), _position(position) {}

	byte next() {
		const byte value = _position < _size ? _data[_position] : 0;
		_position++;
		return value;
	}

	byte peek() const { return _position < _size ? _data[_position] : 0; }

	// The lookup cell of the next colour: the five high bits of red and green and the four of blue.
	uint nextCell(uint depth) {
		if (depth == 16) {
			const uint high = next();
			const uint low = next();
			return (((high << 8) | low) & 0x7FFE) >> 1;
		}

		const uint red = next();
		const uint green = next();
		const uint blue = next();
		return ((red >> 3) << 9) | ((green >> 3) << 4) | (blue >> 4);
	}

private:
	const byte *_data;
	uint32 _size;
	uint32 _position;
};

class RowWriter {
public:
	RowWriter(Graphics::Surface &destination, const uint32 *lookup, uint depth, bool dither, int column) : _lookup(lookup), _depth(depth), _dither(dither),
		_column((uintptr)column), _start((byte *)destination.getPixels()), _end(_start + (size_t)destination.pitch * destination.h) {}

	// Draw one row, the rows that come before it counted from the first one of the sample.
	void drawRow(Source &source, byte *row, int rowNumber) const {
		byte *pixel = row;
		uint skip = source.next();

		for (;;) {
			pixel += (int)skip - 1;

			int code = (int8)source.next();
			while (code != 0) {
				if (code == -1)
					return;

				if (code < 0) {
					const uint cell = source.nextCell(_depth);
					for (int copy = 0; copy < -code; copy++)
						put(pixel++, row, cell, rowNumber);
				} else {
					for (int unit = 0; unit < code; unit++)
						put(pixel++, row, source.nextCell(_depth), rowNumber);
				}

				code = (int8)source.next();
			}

			skip = source.next();
			if (skip == 0)
				return;
		}
	}

private:
	void put(byte *pixel, const byte *row, uint cell, int rowNumber) const {
		// a run that leaves the surface draws nothing there
		if (pixel < _start || pixel >= _end)
			return;

		// the rows of the buffer of the original are a multiple of four bytes long: the column of the pattern goes by the place in the row
		const uintptr place = ((uintptr)_start & 3) + _column + (uintptr)(pixel - row);
		uint variant = 0;
		if (_dither && _depth == 16)
			variant = kPattern4x4[rowNumber & 3][place & 3];
		else if (_dither)
			variant = (uint)((rowNumber & 1) * 2) + (uint)(place & 1);

		*pixel = (byte)(_lookup[cell] >> (8 * variant));
	}

	const uint32 *_lookup;
	uint _depth;
	bool _dither;
	uintptr _column;
	byte *_start;
	byte *_end;
};

} // End of anonymous namespace

bool decodeRleIndexed(const byte *data, uint32 size, uint depth, bool dither, Graphics::Surface &destination, const IndexedDevice &device, int column) {
	// the chunks with the top bit of their size set are not images: they are skipped
	uint32 offset = 0;
	for (;;) {
		if (size - offset < 6 || offset > size)
			return false;

		const uint32 word = READ_BE_UINT32(data + offset);
		if ((int32)word >= 0)
			break;

		const uint32 chunkSize = word & 0xFFFFFF;
		if (chunkSize == 0 || chunkSize > size - offset)
			return false;

		offset += chunkSize;
	}

	const uint headerLength = READ_BE_UINT16(data + offset + 4);
	int startRow = 0;
	int rowCount = destination.h;
	if (headerLength != 0) {
		if (size - offset < 12)
			return false;

		startRow = READ_BE_UINT16(data + offset + 6);
		const int lines = READ_BE_UINT16(data + offset + 10);
		if (lines != 0)
			rowCount = lines;
	}

	if (offset + 6 + headerLength > size)
		return false;

	Source source(data, size, offset + 6 + headerLength);
	const RowWriter writer(destination, device.ditherLookup(), depth, dither, column);
	byte *row = (byte *)destination.getPixels() + (size_t)startRow * destination.pitch;
	for (int number = 0; number < rowCount; number++) {
		if (source.peek() == 0)
			break;

		writer.drawRow(source, row, number);
		row += destination.pitch;
	}

	return true;
}

} // End of namespace QuickTimeModern

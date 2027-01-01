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

#include "video/quicktime/modern/sprite_coverage.h"

#include "common/endian.h"

namespace QuickTimeModern {

namespace {

// How a row of the data is made of units: a unit is the bytes that a code stands for, and holds
// one pixel, or the four pixels of a byte of indexes (the units of the lower depths are four bytes
// of indexes).
struct UnitShape {
	uint bytes;
	uint pixels;
};

bool unitShapeOf(uint depth, UnitShape &shape) {
	// the depths of grey pictures are the colour depths plus 32
	if (depth > 32)
		depth -= 32;

	switch (depth) {
	case 2:
	case 4:
	case 8:
		shape.bytes = 4;
		shape.pixels = 32 / depth;
		return true;
	case 16:
		shape.bytes = 2;
		shape.pixels = 1;
		return true;
	case 24:
		shape.bytes = 3;
		shape.pixels = 1;
		return true;
	case 32:
		shape.bytes = 4;
		shape.pixels = 1;
		return true;
	default:
		return false;
	}
}

class RowReader {
public:
	RowReader(const byte *data, uint32 size, const UnitShape &shape, bool indexes, int width, int height, Common::Array<byte> &drawn,
			Common::Array<byte> &hit) : _data(data), _size(size), _shape(shape), _indexes(indexes), _width(width), _height(height), _drawn(drawn), _hit(hit),
			_at(0) {}

	void seek(uint32 offset) { _at = offset; }

	// Whether another row starts here: the data ends with a row that starts with 0.
	bool hasRow() const { return _at < _size && _data[_at] != 0; }

	// Read one row and mark what it writes.
	//
	// A row is a list of segments. A segment starts with a skip (the number of units to move on
	// plus one), goes on with packets and ends with a packet of 0. A packet above 0 is followed
	// by that many units, one below -1 by a unit that is repeated as many times as the packet
	// says, and -1 ends the row at once. After the packet of 0 comes the skip of the next
	// segment, and a skip of 0 ends the row.
	//
	// @return false when the data stops before the row does
	bool readRow(int row) {
		int unit = 0;
		int skip = nextByte();
		if (skip < 0)
			return false;

		do {
			int packet = nextSigned();
			if (packet == kEnd)
				return false;

			unit += skip - 1;
			while (packet != 0) {
				int count;
				uint32 next;
				bool repeated;

				if (packet < 0) {
					if (packet == -1)
						return true;

					count = -packet;
					next = _at + _shape.bytes;
					repeated = true;
				} else {
					count = packet;
					next = _at + _shape.bytes * packet;
					repeated = false;
				}

				if (next >= _size)
					return false;

				mark(row, unit, count, repeated);
				unit += count;
				_at = next;
				packet = nextSigned();
			}

			skip = nextByte();
			if (skip < 0)
				return false;
		} while (skip != 0);

		return true;
	}

private:
	enum { kEnd = 1000 };

	const byte *_data;
	uint32 _size;
	UnitShape _shape;
	bool _indexes;
	int _width;
	int _height;
	Common::Array<byte> &_drawn;
	Common::Array<byte> &_hit;
	uint32 _at;

	int nextByte() {
		if (_at >= _size)
			return -1;

		return _data[_at++];
	}

	int nextSigned() {
		if (_at >= _size)
			return kEnd;

		return (int8)_data[_at++];
	}

	// The units from here are written to the row: count of them, which are all the one that is here
	// when repeated
	void mark(int row, int unit, int count, bool repeated) {
		if (row < 0 || row >= _height)
			return;

		for (int i = 0; i < count; i++) {
			const byte *bytes = _data + _at + (repeated ? 0 : i * _shape.bytes);
			for (uint k = 0; k < _shape.pixels; k++) {
				const int x = (unit + i) * (int)_shape.pixels + (int)k;
				if (x < 0 || x >= _width)
					continue;

				const uint at = (uint)(row * _width + x);
				_drawn[at] = 255;

				// the test reads the bytes of a unit of indexes from the last to the first
				_hit[at] = !_indexes || bytes[_shape.bytes - 1 - k] != 0 ? 255 : 0;
			}
		}
	}
};

bool allSet(const Common::Array<byte> &alpha) {
	for (uint i = 0; i < alpha.size(); i++) {
		if (alpha[i] == 0)
			return false;
	}

	return true;
}

} // End of anonymous namespace

void buildImageCoverage(const QuickTime::SampleDescription &description, const byte *data, uint32 size, Matte &drawn, Matte &shape) {
	drawn = Matte();
	shape = Matte();

	if (description.format != MKTAG('r', 'l', 'e', ' '))
		return;

	UnitShape unit;
	const int width = description.video.width;
	const int height = description.video.height;
	if (width == 0 || height == 0 || !unitShapeOf(description.video.depth, unit))
		return;

	// chunks that have the top bit of their first number set are not pictures: they are passed over
	uint32 start = 0;
	for (;;) {
		if (size - start < 6)
			return;

		const uint32 head = READ_BE_UINT32(data + start);
		if ((int32)head >= 0)
			break;

		const uint32 length = head & 0xFFFFFF;
		if (length == 0 || length > size - start)
			return;

		start += length;
	}

	// after the size comes a number that tells how long the header is; a header that is not empty
	// says which rows the data holds
	const uint16 headerSize = READ_BE_UINT16(data + start + 4);
	int firstRow = 0;
	int rowCount = 0;
	if (headerSize != 0) {
		if (headerSize < 8 || size - start < 12)
			return;

		firstRow = READ_BE_UINT16(data + start + 6);
		rowCount = READ_BE_UINT16(data + start + 10);
	}

	if (rowCount == 0 || rowCount > height - firstRow)
		rowCount = height - firstRow;

	const uint32 rowsAt = start + 6 + headerSize;
	if (rowsAt >= size)
		return;

	// the test of a picture of indexes is made for the depth of 8 only, and the others have no test
	// of the pixels
	const uint depth = description.video.depth;
	const bool indexes = depth == 8;
	const bool tested = depth == 8 || depth == 16 || depth == 24 || depth == 32;

	Common::Array<byte> written;
	Common::Array<byte> hit;
	written.resize((uint)(width * height));
	hit.resize((uint)(width * height));
	memset(written.data(), 0, written.size());
	memset(hit.data(), 0, hit.size());

	RowReader reader(data, size, unit, indexes, width, height, written, hit);
	reader.seek(rowsAt);
	for (int row = firstRow; row < firstRow + rowCount; row++) {
		if (!reader.hasRow())
			break;

		if (!reader.readRow(row))
			return;
	}

	if (!allSet(written)) {
		drawn.bounds = Common::Rect(width, height);
		drawn.alpha = written;
	}

	if (tested && !allSet(hit)) {
		shape.bounds = Common::Rect(width, height);
		shape.alpha = hit;
	}
}

} // End of namespace QuickTimeModern

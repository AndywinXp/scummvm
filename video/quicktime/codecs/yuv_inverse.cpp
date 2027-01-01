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

#include "video/quicktime/codecs/yuv_inverse.h"

namespace QuickTime {

namespace {

const int kBits = 5;
const int kSide = 1 << kBits;
const uint kCells = kSide * kSide * kSide;
const uint16 kEmpty = 0x8000;

// The ring of the fill holds this many cells; a fill with more cells waiting loses the oldest.
const uint kRingSize = 7680;

} // End of anonymous namespace

InverseTable::InverseTable(const byte *palette, uint colors) : _write(0) {
	_cells.resize(kCells);
	for (uint i = 0; i < kCells; i++)
		_cells[i] = kEmpty;

	_ring.resize(kRingSize);

	// the first entry, the last one, then the ones between
	if (colors > 0) {
		seed(palette, 0);
		seed(palette, colors - 1);
	}

	for (uint i = 1; i + 1 < colors; i++)
		seed(palette, i);

	fill();
}

uint InverseTable::cellOf(int red, int green, int blue) const {
	return blue + kSide * (green + red * kSide);
}

void InverseTable::queue(uint index, int red, int green, int blue) {
	if (_write == kRingSize)
		_write = 0;

	Cell &cell = _ring[_write++];
	cell.index = (uint16)index;
	cell.red = (uint16)red;
	cell.green = (uint16)green;
	cell.blue = (uint16)blue;
}

void InverseTable::seed(const byte *palette, uint index) {
	// the components of a table have 16 bits, which are twice the byte
	const int red = (palette[index * 3] * 257) >> (16 - kBits);
	const int green = (palette[index * 3 + 1] * 257) >> (16 - kBits);
	const int blue = (palette[index * 3 + 2] * 257) >> (16 - kBits);
	uint16 &cell = _cells[cellOf(red, green, blue)];
	if (cell == kEmpty) {
		cell = (uint16)index;
		queue(index, red, green, blue);
	}
}

void InverseTable::claim(const Cell &from, int red, int green, int blue) {
	uint16 &cell = _cells[cellOf(red, green, blue)];
	if (cell == kEmpty) {
		cell = from.index;
		queue(from.index, red, green, blue);
	}
}

void InverseTable::fill() {
	Cell current = _ring[0];
	uint read = 1;
	for (;;) {
		const int red = current.red;
		const int green = current.green;
		const int blue = current.blue;
		if (blue != kSide - 1)
			claim(current, red, green, blue + 1);

		if (blue != 0)
			claim(current, red, green, blue - 1);

		if (green != kSide - 1)
			claim(current, red, green + 1, blue);

		if (green != 0)
			claim(current, red, green - 1, blue);

		if (red != kSide - 1)
			claim(current, red + 1, green, blue);

		if (red != 0)
			claim(current, red - 1, green, blue);

		if (read == kRingSize)
			read = 0;

		if (read == _write)
			break;

		current = _ring[read++];
	}
}

} // End of namespace QuickTime

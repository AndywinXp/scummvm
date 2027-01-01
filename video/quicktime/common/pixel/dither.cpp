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

#include "video/quicktime/common/pixel/dither.h"

#include "common/array.h"
#include "common/util.h"

namespace QuickTime {

namespace {

const uint16 kBlackCell = 0;
const uint16 kWhiteCell = DitherTable::kCells - 1;

// Breadth first fill of the colour cells. Every cell holds a label: the index of the palette entry
// that owns it in the high byte, and a non zero low byte once it is claimed. The cells to expand
// wait in a ring buffer whose size is part of the behaviour: a fill that keeps queueing cells wraps
// it and overwrites the oldest ones.
class CellFill {
public:
	CellFill(uint queueSlots) : _label(DitherTable::kCells), _queue(queueSlots), _read(0), _write(0), _count(0) {
		for (uint i = 0; i < DitherTable::kCells; i++)
			_label[i] = 0;
	}

	uint16 label(uint16 cell) const { return _label[cell]; }
	void setLabel(uint16 cell, uint16 label) { _label[cell] = label; }

	void enqueue(uint16 cell) {
		_count++;
		_queue[_write++] = cell;
		if (_write == _queue.size())
			_write = 0;
	}

	// The counter is 16 bits wide, so a fill that queues more than 65535 cells more than it expands
	// ends as if the queue was empty.
	bool dequeue(uint16 &cell) {
		uint16 count = _count;
		_count = (uint16)(count - 1);
		if (count == 0)
			return false;

		cell = _queue[_read++];
		if (_read == _queue.size())
			_read = 0;

		return true;
	}

	void claim(uint16 cell, uint16 label) {
		if ((_label[cell] & 0xFF) == 0) {
			_label[cell] = label;
			enqueue(cell);
		}
	}

	// The queue starts with two reserved slots and the cells of the palette from the third on. The
	// extreme cells go in front of them.
	void startExpansion(bool black, bool white) {
		uint position = 2;
		_count = (uint16)(_count - 2);

		if (white) {
			_queue[--position] = kWhiteCell;
			_count++;
		}

		if (black) {
			_queue[--position] = kBlackCell;
			_count++;
		}

		_read = position;
	}

	// Every cell gets the label of the first cell that reaches it. The six neighbours are taken in
	// the order blue, green and red, each up before down.
	void expand() {
		uint16 cell;
		while (dequeue(cell)) {
			uint16 label = _label[cell];

			if ((cell & 0x000F) != 0x000F)
				claim(cell + 1, label);

			if ((cell & 0x000F) != 0)
				claim(cell - 1, label);

			if ((cell & 0x01F0) != 0x01F0)
				claim(cell + 0x10, label);

			if ((cell & 0x01F0) != 0)
				claim(cell - 0x10, label);

			if ((cell & 0x3E00) != 0x3E00)
				claim(cell + 0x200, label);

			if ((cell & 0x3E00) != 0)
				claim(cell - 0x200, label);
		}
	}

private:
	Common::Array<uint16> _label;
	Common::Array<uint16> _queue;
	uint _read;
	uint _write;
	uint16 _count;
};

inline byte clampAdd(byte cell, byte carried, byte matched) {
	return (byte)CLIP<int>((int)cell + (int)carried - (int)matched, 0, 255);
}

} // End of anonymous namespace

DitherTable::DitherTable() {
	memset(_data, 0, sizeof(_data));
}

void DitherTable::build(const byte *palette, uint colorCount, Version version) {
	assert(colorCount >= 1 && colorCount <= 256);

	CellFill fill(version >= kVersion2_12 ? 16248 : 16252);
	fill.enqueue(0);
	fill.enqueue(0);

	// Before 2.12 both extreme cells are seeded whatever the palette holds
	bool black = version < kVersion2_12;
	bool white = version < kVersion2_12;

	for (uint i = 0; i < colorCount; i++) {
		uint16 label = (uint16)((i << 8) | 1);
		uint16 colorCell = cell(palette[i * 3], palette[i * 3 + 1], palette[i * 3 + 2]);

		// The entry with the highest index owns the extreme cells
		if (colorCell == kBlackCell) {
			if (label > fill.label(kBlackCell))
				fill.setLabel(kBlackCell, label);

			black = true;
		} else if (colorCell == kWhiteCell) {
			if (label > fill.label(kWhiteCell))
				fill.setLabel(kWhiteCell, label);

			white = true;
		} else {
			fill.claim(colorCell, label);
		}
	}

	fill.startExpansion(black, white);
	fill.expand();

	for (uint i = 0; i < kCells; i++)
		_data[i] = (byte)(fill.label(i) >> 8);

	// Phases 1 to 3: the colour of the cell plus the error that the previous phases left behind
	uint index = 0;
	for (uint red = 0; red < 0x100; red += 8) {
		for (uint green = 0; green < 0x100; green += 8) {
			for (uint blue = 0; blue < 0x100; blue += 16, index++) {
				byte carriedRed = red;
				byte carriedGreen = green;
				byte carriedBlue = blue;
				byte matched = _data[index];

				for (uint phase = 1; phase < kPhases; phase++) {
					const byte *entry = palette + matched * 3;
					carriedRed = clampAdd(red, carriedRed, entry[0] & 0xF8);
					carriedGreen = clampAdd(green, carriedGreen, entry[1] & 0xF8);
					carriedBlue = clampAdd(blue, carriedBlue, entry[2] & 0xF0);
					matched = _data[cell(carriedRed, carriedGreen, carriedBlue)];
					_data[phase * kCells + index] = matched;
				}
			}
		}
	}
}

} // End of namespace QuickTime

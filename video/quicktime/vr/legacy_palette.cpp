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

#include "video/quicktime/vr/legacy_palette.h"

#include "common/endian.h"
#include "common/util.h"

namespace QuickTimeVr {

namespace {

// The ring of cells that wait to be spread from.
const uint kQueueWords = 0x3F78;

// The cell of a colour: five bits of red, five of green, four of blue.
uint16 cellOf(const byte *color) {
	return (uint16)(((color[0] >> 3) << 9) | ((color[1] >> 3) << 4) | (color[2] >> 4));
}

class CellSpread {
public:
	CellSpread() : _read(0), _write(0), _count(0) {
		for (uint i = 0; i < LegacyDitherTables::kCells; i++)
			_label[i] = 0;

		for (uint i = 0; i < kQueueWords; i++)
			_queue[i] = 0;
	}

	uint16 label(uint cell) const { return _label[cell]; }
	void setLabel(uint cell, uint16 label) { _label[cell] = label; }

	void push(uint16 cell) {
		_count++;
		_queue[_write++] = cell;
		if (_write >= kQueueWords)
			_write = 0;
	}

	void claim(uint cell, uint16 label) {
		if ((_label[cell] & 0xFF) == 0) {
			_label[cell] = label;
			push((uint16)cell);
		}
	}

	// The two cells that were queued first are replaced by the darkest and the lightest cell, whose
	// colours are always spread from, and two more cells than were queued are read: the counter is
	// 16 bits wide and the words that are read past the last cell are the ones that were not
	// written.
	void startSpreading() {
		_count = (uint16)(_count - 2);
		_queue[3] = 0x3FFF;
		_count++;
		_queue[2] = 0;
		_count++;
		_read = 2;
	}

	void spread() {
		for (;;) {
			uint16 before = _count;
			_count = (uint16)(_count - 1);
			if (before == 0)
				return;

			uint cell = _queue[_read++];
			if (_read >= kQueueWords)
				_read = 0;

			uint16 owner = _label[cell];

			// The six neighbours: up and down in blue, in green and in red.
			if ((cell & 0x000F) != 0x000F)
				claim(cell + 0x0001, owner);

			if ((cell & 0x000F) != 0)
				claim(cell - 0x0001, owner);

			if ((cell & 0x01F0) != 0x01F0)
				claim(cell + 0x0010, owner);

			if ((cell & 0x01F0) != 0)
				claim(cell - 0x0010, owner);

			if ((cell & 0x3E00) != 0x3E00)
				claim(cell + 0x0200, owner);

			if ((cell & 0x3E00) != 0)
				claim(cell - 0x0200, owner);
		}
	}

private:
	uint16 _label[LegacyDitherTables::kCells];
	uint16 _queue[kQueueWords];
	uint _read;
	uint _write;
	uint16 _count;
};

byte clampChannel(int value) {
	return (byte)CLIP<int>(value, 0, 255);
}

// Add the error of a choice to the colour that is carried: the colour of the cell plus the colour
// carried so far, minus what the palette colour that was chosen has in the bits that a cell keeps.
void carryError(const byte *cellColor, byte *carried, const byte *chosen) {
	carried[0] = clampChannel((int)cellColor[0] + (int)carried[0] - (int)(chosen[0] & 0xF8));
	carried[1] = clampChannel((int)cellColor[1] + (int)carried[1] - (int)(chosen[1] & 0xF8));
	carried[2] = clampChannel((int)cellColor[2] + (int)carried[2] - (int)(chosen[2] & 0xF0));
}

} // End of anonymous namespace

LegacyDitherTables::LegacyDitherTables() {
	for (uint phase = 0; phase < kPhases; phase++) {
		for (uint cell = 0; cell < kCells; cell++)
			_tables[phase][cell] = 0;
	}
}

void LegacyDitherTables::build(const byte *palette) {
	CellSpread spread;

	// Two words are reserved at the start of the queue; the cells of the palette are queued after
	// them.
	spread.push(0xFFFF);
	spread.push(0xFFFF);

	for (uint i = 0; i < 256; i++) {
		uint16 cell = cellOf(palette + i * 3);
		uint16 label = (uint16)((i << 8) | 1);

		if (cell == 0 || cell == kCells - 1) {
			// The colour with the highest number owns the darkest and the lightest cell.
			if (label > spread.label(cell))
				spread.setLabel(cell, label);
		} else {
			spread.claim(cell, label);
		}
	}

	spread.startSpreading();
	spread.spread();

	for (uint cell = 0; cell < kCells; cell++)
		_tables[0][cell] = (byte)(spread.label(cell) >> 8);

	// The colour of every cell is its lowest corner: red and green in steps of 8 and blue in steps
	// of 16.
	uint cell = 0;
	for (uint red = 0; red < 0x100; red += 8) {
		for (uint green = 0; green < 0x100; green += 8) {
			for (uint blue = 0; blue < 0x100; blue += 16, cell++) {
				byte cellColor[3] = {(byte)red, (byte)green, (byte)blue};
				byte carried[3] = {(byte)red, (byte)green, (byte)blue};
				byte chosen = _tables[0][cell];

				for (uint phase = 1; phase < kPhases; phase++) {
					carryError(cellColor, carried, palette + chosen * 3);
					chosen = _tables[0][cellOf(carried)];
					_tables[phase][cell] = chosen;
				}
			}
		}
	}
}

void LegacyDitherTables::setTables(const byte *tables) {
	for (uint phase = 0; phase < kPhases; phase++) {
		for (uint cell = 0; cell < kCells; cell++)
			_tables[phase][cell] = tables[phase * kCells + cell];
	}
}

void LegacyDitherTables::convert(const byte *source, int sourceRowBytes, int columns, int rows, byte *destination, int destinationStride) const {
	for (int row = 0; row < rows; row++) {
		const byte *in = source + row * sourceRowBytes;
		byte *out = destination + row * destinationStride;

		for (int column = 0; column < columns; column++)
			out[column] = index(row, column, READ_LE_UINT16(in + 2 * column));
	}
}

} // End of namespace QuickTimeVr

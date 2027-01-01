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

#ifndef VIDEO_QUICKTIME_CODECS_YUV_INVERSE_H
#define VIDEO_QUICKTIME_CODECS_YUV_INVERSE_H

#include "common/array.h"
#include "common/scummsys.h"

namespace QuickTime {

/**
 * The entry that is nearest to each cell of the colour space (5 bits for each component), as the
 * system finds it: the entries are put in the cells of their colours, and the empty cells take the
 * entry of a neighbour in a breadth first search that goes over blue, green and red, below and
 * above in turn.
 */
class InverseTable {
public:
	/**
	 * @param palette  Red, green and blue bytes of the entries.
	 * @param colors   The number of entries.
	 */
	InverseTable(const byte *palette, uint colors);

	/**
	 * The entry of a cell, which has its 5 bit components as blue, then green,
	 * then red.
	 */
	byte entry(uint cell) const { return (byte)_cells[cell]; }

private:
	struct Cell {
		uint16 index;
		uint16 red;
		uint16 green;
		uint16 blue;
	};

	uint cellOf(int red, int green, int blue) const;
	void queue(uint index, int red, int green, int blue);
	void seed(const byte *palette, uint index);
	void claim(const Cell &from, int red, int green, int blue);
	void fill();

	Common::Array<uint16> _cells;
	Common::Array<Cell> _ring;
	uint _write;
};

} // End of namespace QuickTime

#endif

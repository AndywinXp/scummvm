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

#ifndef VIDEO_QUICKTIME_VR_LEGACY_PALETTE_H
#define VIDEO_QUICKTIME_VR_LEGACY_PALETTE_H

#include "common/scummsys.h"

/**
 * @file
 * The tables that put the pictures of the first-generation panorama player on
 * a display of 256 colours.
 *
 * The player draws in 5-5-5 words and turns them into palette indices with an
 * ordered dither. Four tables of 16384 indices serve it, one for each phase of
 * the pattern; a table is indexed by the 14 bits that remain of a 5-5-5 word
 * when its lowest bit is dropped (five bits of red, five of green, four of
 * blue).
 */

namespace QuickTimeVr {

class LegacyDitherTables {
public:
	static const uint kCells = 0x4000;
	static const uint kPhases = 4;

	LegacyDitherTables();

	/**
	 * Build the tables for a palette.
	 *
	 * The first table has the nearest colour of every cell. It is found by
	 * spreading outwards from the colours of the palette, a cell at a time, and
	 * the queue of cells that were reached is part of the result: the palette
	 * colours that were queued first are not spread from, and a cell is given
	 * to the first colour that reaches it. The other three tables hold the
	 * colour that is found after the error of the one before is added to the
	 * cell.
	 *
	 * @param palette  The red, green and blue bytes of the 256 colours.
	 */
	void build(const byte *palette);

	/** The phase of the dither pattern of a pixel. */
	static uint phase(uint row, uint column) {
		static const byte kRowPhase[4] = {0, 3, 1, 2};
		return (kRowPhase[row & 3] + column) & 3;
	}

	/**
	 * The palette index for a pixel.
	 *
	 * @param pixel   The 5-5-5 word of the pixel.
	 */
	byte index(uint row, uint column, uint16 pixel) const {
		return _tables[phase(row, column)][(pixel >> 1) & (kCells - 1)];
	}

	/** One of the four tables; the first has the nearest colours. */
	const byte *table(uint phase) const { return _tables[phase]; }

	/** Take four tables that were built elsewhere, one after the other. */
	void setTables(const byte *tables);

	/**
	 * Turn rows of 5-5-5 words into palette indices.
	 *
	 * @param source             The first word of the first row, little endian.
	 * @param sourceRowBytes     The distance in bytes between two rows of words.
	 * @param columns            How many pixels to convert in every row.
	 * @param destination        Receives the indices.
	 * @param destinationStride  The distance in bytes between two rows of indices.
	 */
	void convert(const byte *source, int sourceRowBytes, int columns, int rows, byte *destination, int destinationStride) const;

private:
	byte _tables[kPhases][kCells];
};

} // End of namespace QuickTimeVr

#endif

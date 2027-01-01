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

#ifndef VIDEO_QUICKTIME_COMMON_PIXEL_DITHER_H
#define VIDEO_QUICKTIME_COMMON_PIXEL_DITHER_H

#include "common/scummsys.h"

#include "video/quicktime/types.h"

namespace QuickTime {

/**
 * The four-phase RGB554 table of the original.
 *
 * It has 0x4000 entries per phase, one palette index each. Phase 0 is the
 * nearest palette entry of every colour cell, found with a breadth first fill
 * from the palette colours. Phases 1 to 3 are the entries chosen after the
 * quantisation error of the previous phase was added to the cell.
 *
 * The construction is the one of Image::DitherCodec::createQuickTimeDitherTable
 * for the releases where the two agree. The differences, the seeds of black
 * and white and the size of the queue, depend on the release.
 */
class DitherTable {
public:
	static const uint kCells = 0x4000;
	static const uint kPhases = 4;

	DitherTable();

	/**
	 * Build the table for a palette.
	 *
	 * @param palette     Red, green and blue bytes of every entry.
	 * @param colorCount  The number of entries, 1 to 256.
	 */
	void build(const byte *palette, uint colorCount, Version version);

	byte lookup(uint phase, uint16 rgb554) const { return _data[phase * kCells + rgb554]; }

	/**
	 * Look up the entry that the original finds for a 16 bit word.
	 *
	 * The converters of the original index the table with the word shifted down
	 * by one bit and never take the top bit of the word away, so a word that has
	 * it set reaches into the table of the next phase. The table of the last
	 * phase reaches past its end: what the original reads there belongs to
	 * whatever the allocator placed after the table, and is taken as 0 here.
	 *
	 * @param phase  The phase of the pixel, 0 to 3.
	 * @param key    The word shifted down by one bit, 0 to 0x7FFF.
	 */
	byte lookupWordKey(uint phase, uint key) const {
		const uint index = phase * kCells + key;
		return index < kPhases * kCells ? _data[index] : 0;
	}

	const byte *data() const { return _data; }

	/**
	 * The colour cell of an 8 bit colour: 5 bits of red, 5 of green and the 4
	 * high bits of blue.
	 */
	static uint16 cell(byte red, byte green, byte blue) {
		return (uint16)(((red & 0xF8) << 6) | ((green & 0xF8) << 1) | (blue >> 4));
	}

	/**
	 * The phase of the pixel in a row and a column.
	 *
	 * The rows take the phases 0, 3, 1 and 2 in turn, and the phase advances by
	 * one per column.
	 */
	static uint plane(int row, int column) {
		static const byte kRowPhase[4] = { 0, 3, 1, 2 };
		return (kRowPhase[row & 3] + column) & 3;
	}

private:
	byte _data[kPhases * kCells];
};

} // End of namespace QuickTime

#endif

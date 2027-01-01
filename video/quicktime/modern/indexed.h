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

#ifndef VIDEO_QUICKTIME_MODERN_INDEXED_H
#define VIDEO_QUICKTIME_MODERN_INDEXED_H

#include "common/array.h"
#include "common/scummsys.h"

#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * The number of cells of the colour cube that a dither lookup has: 32 steps of
 * red and of green and 16 of blue.
 */
static const uint kDitherLookupCells = 0x4000;

/**
 * Build the lookup that turns a colour into the palette entries that dither it.
 *
 * Modern QuickTime does not dither with a table of four patterns of the whole
 * colour space. A colour is cut to a cell of 5 bits of red, 5 of green and 4 of
 * blue (red varies the slowest) and the cell holds, in one 32 bit number, the
 * entries of the palette for the steps of the dither: the first sample is the
 * entry nearest to the colour and every next one the entry nearest to the
 * colour with the error of the previous ones added. A palette of two entries
 * has a pattern of black and white pixels for the grey of the cell instead.
 *
 * The cube is walked in steps of 8 for red and green and of 17 for blue. 3.0
 * steps over the red and the green values that have the bits 3 and 4 clear (they
 * move on by one more), so its cells are not on the grid of the cell index and
 * its table is a little shorter.
 *
 * @param rgb          Red, green and blue bytes of the entries of the palette.
 * @param inverse      The inverse table of the palette: 4096 entries, 16 steps for each channel.
 * @param skipsValues  Whether the cube is walked as 3.0 does.
 * @param entries      Receives kDitherLookupCells numbers; the cells that the walk does not reach
 *                     are 0.
 */
void buildDitherLookup(const byte *rgb, uint colors, const byte *inverse, bool skipsValues, uint32 *entries);

/**
 * Build the table that tells which entry of a grey colour table stands for each
 * of the 256 levels of grey.
 *
 * The entries that the colour table has are placed at their own level; the
 * levels between them take the entry of a neighbour, a level at a time from
 * below and from above in turn, until all of them are taken.
 *
 * @param rgb     Red, green and blue bytes of the entries of the colour table.
 * @param links   Receives 256 entries.
 */
void buildGrayLinks(const byte *rgb, uint colors, byte *links);

/**
 * An indexed device (a destination of 1, 2, 4 or 8 bits) as the transfer kernels
 * see it: its colour table and the lookup that the dither of the release builds
 * from it.
 */
class IndexedDevice {
public:
	explicit IndexedDevice(QuickTime::Version version);

	/**
	 * Set the colour table of the device.
	 *
	 * The default table of a depth comes with the inverse table of the system.
	 * Another table gets an inverse table that holds the nearest entry of every
	 * cell, which is not exactly what the system makes of it.
	 *
	 * @param depth   The bits of the data: 1, 2, 4 or 8.
	 * @param rgb     Red, green and blue bytes of every entry.
	 */
	void setPalette(uint depth, const byte *rgb, uint colors);

	uint depth() const { return _depth; }
	uint colors() const { return _colors; }
	const byte *palette() const { return _palette; }

	/**
	 * Whether the colour table is the one that a display of this depth has by
	 * default.
	 */
	bool isStandard() const { return _standard; }

	/**
	 * Whether every entry of the colour table is a grey: such a device is drawn
	 * by the luminance of a colour.
	 */
	bool isGray() const { return _gray; }

	/**
	 * The entry of a grey colour table that stands for a level of grey from 0
	 * to 255.
	 */
	byte grayEntry(uint level) const { return _grayLinks[level]; }

	/**
	 * The entry that stands for a colour when it is copied without dithering to
	 * a device of 1, 2 or 4 bits.
	 */
	byte quantize(byte red, byte green, byte blue) const;

	/**
	 * The entry that stands for a pixel of 15 bits when it is copied without
	 * dithering to a grey device: the luminance is taken from three bytes that
	 * run on from the red field of the pixel (the red with the first three bits
	 * of the green after it, the green with the first three of the blue, and
	 * the blue alone), the arguments being the colour with its channels
	 * extended to 8 bits.
	 */
	byte quantizeDirect16(byte red, byte green, byte blue) const;

	/**
	 * The entry that stands for a colour of a colour table (the colour that an
	 * indexed picture says its data means): the same as quantize() except that
	 * the grey devices work out the luminance from the 16 bit components of the
	 * table, where the pixels of a direct picture have 8 bits.
	 */
	byte quantizeEntry(byte red, byte green, byte blue) const;

	/**
	 * The entry that stands for a colour when a transfer mode combines it with
	 * what is there: the nearest entry through the inverse table, except for the
	 * black and white device, which goes by luminance.
	 */
	byte mapped(byte red, byte green, byte blue) const;

	/**
	 * The entry that stands for a colour when its channels count with 5 bits, as
	 * those of a pixel of 15 bits do: the black and white device is black below
	 * 16 levels of the weighted sum of the channels, the others take the
	 * nearest entry.
	 */
	byte mappedFiveBits(byte red, byte green, byte blue) const;

	/** The inverse table: the entry that is nearest to a colour by the top four bits of its channels. */
	const byte *inverseTable() const { return _inverse.data(); }

	/** The entry that is nearest to a colour, through the inverse table; the original reads the table in line too. */
	byte nearest(byte red, byte green, byte blue) const {
		return _inverse[((uint)(red >> 4) << 8) | ((uint)(green >> 4) << 4) | (uint)(blue >> 4)];
	}

	/**
	 * The entry that stands for a colour as the colour tables of QuickDraw give it: the one of the
	 * inverse table, or when several entries share its cell, the colour itself or else the
	 * nearest of them.
	 */
	byte entryOf(byte red, byte green, byte blue) const;

	/** The cell of a colour in the dither lookup. */
	static uint cell(byte red, byte green, byte blue) { return ((uint)(red & 0xF8) << 6) | ((uint)(green & 0xF8) << 1) | (blue >> 4); }

	/** The numbers of the cells of the dither lookup. */
	const uint32 *ditherLookup() const { return _lookup.data(); }

	/**
	 * The index that a copy with the dither flag writes for a colour of 8 bits
	 * per channel.
	 *
	 * @param columnsLeft  The number of columns that follow the pixel in its row of the rectangle
	 *                     that is drawn.
	 * @param rowNumber    The row of the pixel in that rectangle, counted from 1.
	 */
	byte dithered(byte red, byte green, byte blue, int columnsLeft, int rowNumber) const;

	/** The index that a copy without the dither flag writes for a colour. */
	byte plain(byte red, byte green, byte blue) const;

private:
	QuickTime::Version _version;
	uint _depth;
	uint _colors;
	byte _palette[256 * 3];
	bool _ready; // the tables below were built for the colour table that the device holds
	bool _standard;
	bool _gray;
	byte _grayLinks[256];
	byte _links[256];
	uint _collisions;
	Common::Array<byte> _inverse;
	Common::Array<uint32> _lookup;
};

} // End of namespace QuickTimeModern

#endif

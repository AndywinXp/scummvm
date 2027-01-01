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

#ifndef VIDEO_QUICKTIME_CODECS_YUV_ENTRIES_H
#define VIDEO_QUICKTIME_CODECS_YUV_ENTRIES_H

#include "common/array.h"
#include "common/rect.h"
#include "common/scummsys.h"

#include "video/quicktime/codecs/qt_codecs.h"
#include "video/quicktime/types.h"

namespace QuickTime {

/**
 * The noise that component video adds to a colour before it looks it up: 4096 signed bytes.
 */
const byte *yuvNoiseTable();

/**
 * Makes the entries of a display of 256 colours from rows of component video.
 *
 * A row is a run of groups of four bytes: the luma of a pixel, the blue chroma sample of two
 * pixels, the luma of the second pixel and the red chroma sample of the two. The chroma samples are
 * signed.
 *
 * The luma and the chroma samples of a pixel get a little noise and are cut to a cell of the colour
 * space, 4 bits of luma, 5 of blue chroma and 5 of red chroma. A cell has four entries that dither
 * its colour: the entry that the table of the display gives to the colour of the cell, then the
 * ones that it gives with the error of the earlier entries added. The row and the column of the
 * pixel say which of the four it takes.
 */
class YuvEntries {
public:
	/**
	 * @param version  The release.
	 * @param palette  Red, green and blue bytes of the entries of the display.
	 * @param colors   The number of entries.
	 */
	YuvEntries(Version version, const byte *palette, uint colors);

	/**
	 * Where the pixels of a picture come from: pixel i of row j takes the sample at
	 * (startX + i * xStep, startY + j * yStep), positions in 16.16 numbers.
	 */
	struct Sampling {
		int columns;
		int rows;
		int32 startX;
		int32 xStep;
		int32 startY;
		int32 yStep;
	};

	/**
	 * The sampling of a picture that is drawn as it is.
	 */
	static Sampling plain(int columns, int rows);

	/**
	 * The sampling of a picture that a display asks for.
	 *
	 * @param imageWidth  The size of the whole picture.
	 * @param imageHeight  The size of the whole picture.
	 */
	static Sampling of(const DisplayEntries &display, int imageWidth, int imageHeight);

	/**
	 * The sampling of a part of a picture that is drawn larger or smaller.
	 *
	 * @param xScale  The factors of the matrix, 16.16 numbers.
	 * @param yScale  The factors of the matrix, 16.16 numbers.
	 * @param source          The part of the picture that is drawn.
	 * @param imageWidth      The size of the whole picture.
	 * @param columns   The size of the rectangle that it is drawn in.
	 * @param rows   The size of the rectangle that it is drawn in.
	 */
	static Sampling scaled(int32 xScale, int32 yScale, const Common::Rect &source, int imageWidth, int imageHeight, int columns, int rows);

	/** Whether the tables are the ones of this table of colours. */
	bool isFor(const byte *palette, uint colors) const;

	/**
	 * Converts rows of component video.
	 *
	 * @param source         The rows, in groups of four bytes.
	 * @param sourcePitch    The bytes from a row to the next.
	 * @param sourceRows     The number of rows that there are; a pixel that asks for another
	 *                       one is left as it is.
	 * @param misalignment   The address of the first pixel in memory, modulo 8. A row of more
	 *                       than 22 pixels starts with the pixels that reach a multiple of 8,
	 *                       and the noise follows suit.
	 */
	void convert(const byte *source, int sourcePitch, int sourceRows, const Sampling &sampling, byte *destination, int destinationPitch,
		uint misalignment) const;

private:
	static const uint kNoiseSize = 4096;
	static const uint kGuard = 24;

	uint lumaBits(uint noise, uint luma) const { return _lumaBits[noise + luma]; }
	uint chromaBits(const byte *group, uint noise) const;
	uint noiseAt(uint position) const { return _noise[position % kNoiseSize]; }

	Common::Array<byte> _palette;
	Common::Array<byte> _entries;
	byte _noise[kNoiseSize];
	byte _lumaBits[kGuard + 256 + kGuard];
	byte _chromaBits[kGuard + 256 + kGuard];
};

} // End of namespace QuickTime

#endif

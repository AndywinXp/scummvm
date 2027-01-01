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

#ifndef VIDEO_QUICKTIME_CODECS_YUV9_ENTRIES_H
#define VIDEO_QUICKTIME_CODECS_YUV9_ENTRIES_H

#include "common/array.h"
#include "common/scummsys.h"

#include "video/quicktime/common/pixel/dither_noise.h"
#include "video/quicktime/types.h"

namespace QuickTime {

/**
 * Makes the entries of a display of 256 colours from the planes of Sorenson Video 1, as QuickTime
 * 4.1.2 and 5.02 do for a dithering copy.
 *
 * The planes are the ones of Yuv9ToRgb: luma with the levels of video, and one chroma sample for
 * each 4x4 luma samples. A pixel is a cell of the colour space, 5 bits of luma (after the table of
 * levels and a little noise), of blue chroma and of red chroma; the cell has two entries, and the
 * column and the row of the pixel say which of them it takes. The entries come from the table of
 * the display, with the error of the first one added to the colour for the second.
 */
class Yuv9Entries {
public:
	/**
	 * @param version  The release.
	 * @param palette  Red, green and blue bytes of the entries of the display.
	 * @param colors   The number of entries.
	 */
	Yuv9Entries(Version version, const byte *palette, uint colors);

	/** Whether the tables are the ones of this table of colours. */
	bool isFor(const byte *palette, uint colors) const;

	/**
	 * Converts a picture.
	 *
	 * @param lumaPitch      The bytes from a row of luma to the next.
	 * @param u              The blue chroma plane, (width + 3) / 4 samples in a row.
	 * @param v              The red chroma plane.
	 * @param chromaPitch    The bytes from a row of a chroma plane to the next.
	 * @param width          The size of the picture.
	 * @param height         The size of the picture.
	 * @param destination    The entries.
	 * @param misalignment   The address of the first pixel of the picture in memory, modulo 8;
	 *                       the rows are 4 bytes apart at least.
	 */
	void convert(const byte *luma, int lumaPitch, const byte *u, const byte *v, int chromaPitch, int width, int height,
		byte *destination, int destinationPitch, uint misalignment);

private:
	static const int kGuard = 24;

	void widen(const byte *plane, int pitch, int columns, int rows, Common::Array<byte> &widened) const;
	uint lumaBits(int sum) const { return _luma[kGuard + CLIP<int>(sum, -kGuard, 255 + kGuard)]; }
	uint chromaBits(int sum) const { return sum < 0 ? 0 : (sum > 255 ? 0xF8 : (uint)(sum & 0xF8)); }

	Version _version;
	Common::Array<byte> _palette;
	Common::Array<byte> _indexed;
	byte _luma[kGuard + 256 + kGuard];
	LumaNoise _noise;
	Common::Array<byte> _widenedU;
	Common::Array<byte> _widenedV;
};

} // End of namespace QuickTime

#endif

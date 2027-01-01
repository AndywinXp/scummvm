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

#ifndef VIDEO_QUICKTIME_COMMON_PIXEL_DITHER_NOISE_H
#define VIDEO_QUICKTIME_COMMON_PIXEL_DITHER_NOISE_H

#include "common/scummsys.h"

namespace QuickTime {

/**
 * The offsets that the display of QuickTime 4.1.2 and 5.02 adds to the luma
 * of a picture before it cuts the colours of a pixel to 5 bits.
 *
 * The display keeps a table of 4096 offsets, which it makes from the first
 * numbers of the random number generator of QuickDraw, and scales it to the
 * strength that it gives the pictures of the depth. A picture takes the
 * offsets in order, one for each pixel.
 */
class LumaNoise {
public:
	static const int kSize = 4096;

	/**
	 * Makes the table.
	 *
	 * The offsets that the generator gives are between -24 and 22. Each one
	 * becomes the same share of the strength, rounded to the nearest whole
	 * number with the halves up.
	 *
	 * @param strength  The largest offset that a pixel gets. The displays of
	 *                  15 and 16 bits use 4.
	 */
	explicit LumaNoise(int strength);

	/** The offsets in the order in which the pictures take them. */
	const int8 *offsets() const { return _offsets; }

private:
	int8 _offsets[kSize];
};

} // End of namespace QuickTime

#endif

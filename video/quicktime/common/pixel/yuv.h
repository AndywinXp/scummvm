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

#ifndef VIDEO_QUICKTIME_COMMON_PIXEL_YUV_H
#define VIDEO_QUICKTIME_COMMON_PIXEL_YUV_H

#include "common/scummsys.h"

namespace QuickTime {

/**
 * The conversion of Y'CbCr samples with the full range of a byte to red, green
 * and blue, as the QuickTime codecs of packed 4:2:2 pictures do it.
 *
 * The chroma samples are bytes in two's complement: 0 is no colour, and a byte
 * above 127 stands for a negative number. A colour component is
 * the luma plus a contribution of the chroma samples that is cut towards zero,
 * kept between 0 and 255 and then passed through a table of the display gamma.
 * A gamma of 1 is not exactly the identity, because the table is made with
 * floating point numbers and cutting: some levels come out one lower.
 */
class YuvToRgb {
public:
	/**
	 * @param gamma  The exponent of the table of levels; 1 for a picture that
	 *               is shown as it is.
	 */
	explicit YuvToRgb(double gamma);

	/**
	 * Convert one pixel.
	 *
	 * @param cb     The blue chroma sample, from -128 to 127.
	 * @param cr     The red chroma sample, from -128 to 127.
	 */
	void convert(int luma, int cb, int cr, byte &red, byte &green, byte &blue) const {
		const int blueOffset = _blueFromCb[cb + 128];
		const int greenOffset = _greenFromCb[cb + 128] + _greenFromCr[cr + 128];
		const int redOffset = _redFromCr[cr + 128];
		red = _levels[luma + redOffset + kLevelsBelow];
		green = _levels[luma + greenOffset + kLevelsBelow];
		blue = _levels[luma + blueOffset + kLevelsBelow];
	}

private:
	// the table is used for the sums from -256 up to 511
	static const int kLevelsBelow = 256;
	static const int kLevelsSize = 768;

	int16 _blueFromCb[256];
	int16 _greenFromCb[256];
	int16 _redFromCr[256];
	int16 _greenFromCr[256];
	byte _levels[kLevelsSize];
};

} // End of namespace QuickTime

#endif

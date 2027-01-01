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

#ifndef VIDEO_QUICKTIME_COMMON_PIXEL_YUV_VIDEO_RANGE_H
#define VIDEO_QUICKTIME_COMMON_PIXEL_YUV_VIDEO_RANGE_H

#include "common/scummsys.h"

namespace QuickTime {

/**
 * The conversion of Y'CbCr samples in the range of video to red, green and blue, as the converter
 * of packed 4:2:2 pictures of QuickTime 4.1.2 and 5.02 does it.
 *
 * The luma samples of video go from 16 for black to 235 for white. A colour component is the luma
 * plus a contribution of the chroma samples, which are bytes with 128 for no colour; the
 * contribution is cut towards zero. The sum goes through a table that stretches the levels from 16
 * to 234 over the whole range of a byte (a level is cut, not rounded), makes everything below 16
 * black and everything from 235 white.
 */
class VideoRangeYuvToRgb {
public:
	VideoRangeYuvToRgb();

	/**
	 * Converts one pixel.
	 *
	 * @param cb    The blue chroma sample, 128 for no colour.
	 * @param cr    The red chroma sample, 128 for no colour.
	 */
	void convert(int luma, int cb, int cr, byte &red, byte &green, byte &blue) const {
		red = level(luma + _redFromCr[cr]);
		green = level(luma + _greenFromCb[cb] + _greenFromCr[cr]);
		blue = level(luma + _blueFromCb[cb]);
	}

private:
	static const int kBlack = 16;
	static const int kWhite = 235;

	byte level(int sum) const {
		if (sum < kBlack)
			return 0;

		return sum >= kWhite ? 255 : _levels[sum - kBlack];
	}

	byte _levels[kWhite - kBlack];
	int16 _blueFromCb[256];
	int16 _greenFromCb[256];
	int16 _redFromCr[256];
	int16 _greenFromCr[256];
};

} // End of namespace QuickTime

#endif

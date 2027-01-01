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

#ifndef VIDEO_QUICKTIME_COMMON_MPEG_YUV_H
#define VIDEO_QUICKTIME_COMMON_MPEG_YUV_H

#include "common/scummsys.h"
#include "graphics/surface.h"

namespace QuickTime {

/**
 * The three planes of a decoded picture: the luma at the size of the picture and
 * the two chroma planes at half its width and height.
 */
struct MpegPlanes {
	const byte *luma;
	const byte *cb;
	const byte *cr;
	uint lumaPitch;    // The bytes from a row of the luma plane to the next.
	uint chromaPitch;  // The same for the two chroma planes.
	uint width;        // The size of the picture that the planes hold, as it is coded: a whole number of blocks of 16 pixels.
	uint height;

	MpegPlanes() : luma(nullptr), cb(nullptr), cr(nullptr), lumaPitch(0), chromaPitch(0), width(0), height(0) {}
};

/**
 * The colours of a picture of an MPEG video stream, as QuickTime 5 makes them.
 *
 * The luma of a picture is limited to the levels from 16 to 235. Its levels go
 * through a table of the display gamma that spreads those levels over 0 to 255
 * (the exponent 2.2 scaled by 0.4), and the red, green and blue of a pixel are
 * the table entries of the luma plus a contribution of the chroma samples, that
 * is not scaled. The chroma has one sample for a block of two pixels by two
 * rows. At the depths of 15 and 16 bits the table entries have 5 bits, at the
 * others 8.
 */
class MpegYuvConverter {
public:
	MpegYuvConverter();

	/**
	 * Convert a picture to pixels.
	 *
	 * @param surface  Where the pixels go, with 2, 3 or 4 bytes per pixel; the
	 *                 smaller of the sizes of the picture and the surface is
	 *                 converted.
	 */
	void convert(const MpegPlanes &planes, Graphics::Surface &surface) const;

	/**
	 * Convert one pixel at the depth of 8 bits per component.
	 *
	 * @param luma  The luma sample.
	 * @param cb    The blue chroma sample.
	 * @param cr    The red chroma sample.
	 */
	void convertPixel(int luma, int cb, int cr, byte &red, byte &green, byte &blue) const {
		red = _levels[kLevelsBelow + luma + _redFromCr[cr]];
		green = _levels[kLevelsBelow + luma + _greenFromCb[cb] + _greenFromCr[cr]];
		blue = _levels[kLevelsBelow + luma + _blueFromCb[cb]];
	}

private:
	// The table of levels is used for the numbers from -512 up to 767
	static const int kLevelsBelow = 512;
	static const int kLevelsSize = 1280;

	int16 _redFromCr[256];
	int16 _greenFromCb[256];
	int16 _greenFromCr[256];
	int16 _blueFromCb[256];
	byte _levels[kLevelsSize];
};

} // End of namespace QuickTime

#endif

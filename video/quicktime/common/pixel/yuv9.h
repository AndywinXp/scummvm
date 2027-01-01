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

#ifndef VIDEO_QUICKTIME_COMMON_PIXEL_YUV9_H
#define VIDEO_QUICKTIME_COMMON_PIXEL_YUV9_H

#include "common/array.h"
#include "common/scummsys.h"
#include "graphics/surface.h"

#include "video/quicktime/common/pixel/dither_noise.h"

namespace QuickTime {

/**
 * The conversion of planar pictures that have one chroma sample for each 4x4
 * luma samples to red, green and blue, as QuickTime 4.1.2 and 5.02 do it for
 * the video that they decode to this layout.
 *
 * The luma samples are the levels of video from 16 to 235, which the conversion
 * stretches to the whole range of a byte. The chroma samples have 128 for no
 * colour. Before the conversion each chroma plane is widened to one sample for
 * each 2x2 luma samples, with the samples between the original ones averaged
 * (the average of two samples is cut down); the conversion then gives every
 * pixel the chroma sample of its 2x2 block. A colour component is the luma plus a
 * contribution of the chroma samples, rounded to a whole number, and the sum
 * goes through the table of levels.
 *
 * On a display of 15 or 16 bits the sum also has a small offset from a table of
 * noise added to it, and the level is cut to 5 bits.
 */
class Yuv9ToRgb {
public:
	Yuv9ToRgb();

	/**
	 * Converts a picture.
	 *
	 * The chroma planes have (width + 3) / 4 samples in a row and as many rows
	 * as (height + 3) / 4.
	 *
	 * @param lumaPitch    The bytes from a row of it to the next.
	 * @param u            The blue chroma plane.
	 * @param v            The red chroma plane.
	 * @param chromaPitch  The bytes from a row of a chroma plane to the next.
	 * @param width        The size of the picture in pixels.
	 * @param height       The size of the picture in pixels.
	 * @param destination  The pixels, of any format with 8 bit components; the surface has to be at
	 *                     least as large as the picture.
	 */
	void convert(const byte *luma, int lumaPitch, const byte *u, const byte *v, int chromaPitch, int width, int height, Graphics::Surface &destination);

	/**
	 * Converts a picture to the words of a display of 15 or 16 bits, as the
	 * display of QuickTime 4.1.2 and 5.02 does.
	 *
	 * The display adds an offset from its table of noise to the luma of each
	 * pixel before the colours are cut to 5 bits (the green of a 16 bit display
	 * is cut to 5 bits as well). It makes the picture in two passes, first the
	 * even rows and then the odd ones, each pass taking the offsets in order
	 * from a place of its own in the table. It cuts a row into pieces by the
	 * address of the row in memory: a few pixels up to an address that is a
	 * multiple of 8 bytes, blocks of four pixels, and what is left. The two
	 * pixels of a pair in a block take the chroma of the first one, which is the
	 * chroma of both only if the block starts at an even column.
	 *
	 * The planes and the sizes are those of convert().
	 *
	 * @param destination  A surface of words of 15 bits (5-5-5) or of 16 bits
	 *                     (5-6-5), at least as large as the picture.
	 */
	void convertDithered(const byte *luma, int lumaPitch, const byte *u, const byte *v, int chromaPitch, int width, int height,
		Graphics::Surface &destination);

private:
	// The values of the levels for the sums from 16 to 235; anything below is 0 and anything above
	// is 255.
	static const int kLevelFirst = 16;
	static const int kLevelCount = 220;

	// The strength of the noise that the display gives a picture of 15 or 16 bits.
	static const int kNoiseStrength = 4;

	byte level(int sum) const {
		if (sum < kLevelFirst)
			return 0;

		return sum >= kLevelFirst + kLevelCount ? 255 : _levels[sum - kLevelFirst];
	}

	// The 5 bit component for a sum: the top bits of its level.
	uint32 level5(int sum) const { return (uint32)level(sum) >> 3; }

	uint16 packWord(int sum, int cb, int cr, const Graphics::PixelFormat &format) const;
	void widen(const byte *plane, int pitch, int columns, int rows, Common::Array<byte> &widened) const;

	byte _levels[kLevelCount];
	int16 _blueFromCb[256];
	int16 _greenFromCb[256];
	int16 _redFromCr[256];
	int16 _greenFromCr[256];
	LumaNoise _noise;
	Common::Array<byte> _widenedU;
	Common::Array<byte> _widenedV;
};

} // End of namespace QuickTime

#endif

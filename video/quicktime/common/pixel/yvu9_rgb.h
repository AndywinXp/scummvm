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

#ifndef VIDEO_QUICKTIME_COMMON_PIXEL_YVU9_RGB_H
#define VIDEO_QUICKTIME_COMMON_PIXEL_YVU9_RGB_H

#include "common/scummsys.h"
#include "graphics/surface.h"

namespace QuickTime {

/**
 * The conversion of the planes of an Indeo 4 picture to red, green and blue, as the Indeo 4 module
 * does it.
 *
 * The picture has one sample of V and one of U for each 4x4 luma samples. A colour component is the
 * sum of an offset that the chroma samples give, a small bias that depends on the place of the
 * pixel in its 4x4 block (a pattern that adds noise to the levels) and the luma sample; the sum is
 * the index of a table of levels, which has the luma scaled up from the range of video to the whole
 * range and the colour cast of the component taken off.
 *
 * The module has one converter for each pixel size and they do not agree: the one of 32 bits has
 * tables of its own, the one of 24 bits and the ones of 15 and 16 bits share another set, and the
 * pattern of the bias is not the same in them.
 */
class Yvu9ToRgb {
public:
	/** The layout of the pixels that the converter writes. */
	enum Output {
		kOutput32,   // Pixels of 4 bytes with 8 bits for each component, in any order.
		kOutput24,   // Pixels of 3 bytes with blue first.
		kOutput555,  // Words of 16 bits: red in bits 10 to 14, green in 5 to 9 and blue in 0 to 4.
		kOutput565   // Words of 16 bits: red in bits 11 to 15, green in 5 to 10 and blue in 0 to 4.
	};

	explicit Yvu9ToRgb(Output output);

	/**
	 * Converts a picture whose size is a multiple of 4 in both directions; what is left over at the
	 * right and at the bottom stays as it was.
	 *
	 * @param luma         The luma plane: samples of 8 bits.
	 * @param lumaPitch    The bytes from a row of it to the next.
	 * @param v            The red chroma plane, one sample for each 4x4 pixels.
	 * @param u            The blue chroma plane.
	 * @param chromaPitch  The bytes from a row of a chroma plane to the next.
	 * @param width        The size of the picture in pixels.
	 * @param height       The size of the picture in pixels.
	 * @param destination  A surface of the pixel size of the output, at least as large as the
	 *                     picture.
	 */
	void convert(const byte *luma, int lumaPitch, const byte *v, const byte *u, int chromaPitch, int width, int height,
		Graphics::Surface &destination) const;

private:
	// the entries of a table below the first level and above the last that a sum can reach: they
	// hold zero
	static const int kGuard = 8;
	static const int kTableSize = 720;

	void build32();
	void buildShared(int redBits, int greenBits, int redShift);
	void convert32(const byte *luma, int lumaPitch, const byte *v, const byte *u, int chromaPitch, int width, int height,
		Graphics::Surface &destination) const;
	void convert24(const byte *luma, int lumaPitch, const byte *v, const byte *u, int chromaPitch, int width, int height,
		Graphics::Surface &destination) const;
	void convert16(const byte *luma, int lumaPitch, const byte *v, const byte *u, int chromaPitch, int width, int height,
		Graphics::Surface &destination) const;

	Output _output;

	// the chroma terms: for the tables of 32 bits, three small numbers for each sample; for the
	// others, two numbers that hold the red or the blue term in their low nine bits and a part of
	// the green one above them
	uint16 _redFromV[256];
	uint16 _greenFromV[256];
	uint16 _greenFromU[256];
	uint16 _blueFromU[256];
	uint32 _packedV[256];
	uint32 _packedU[256];
	byte _red[kGuard + kTableSize];
	byte _green[kGuard + kTableSize];
	byte _blue[kGuard + kTableSize];
};

} // End of namespace QuickTime

#endif

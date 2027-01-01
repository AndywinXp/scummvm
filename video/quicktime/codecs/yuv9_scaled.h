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

#ifndef VIDEO_QUICKTIME_CODECS_YUV9_SCALED_H
#define VIDEO_QUICKTIME_CODECS_YUV9_SCALED_H

#include "common/array.h"
#include "common/rect.h"
#include "common/scummsys.h"
#include "graphics/surface.h"

#include "video/quicktime/common/pixel/dither_noise.h"

namespace QuickTime {

/**
 * The conversion of the planes of Sorenson Video 1 to the pixels of a rectangle that the picture is
 * drawn in at another size, as QuickTime 4.1.2 and 5.02 make it in one step.
 *
 * The planes have the layout of Yuv9ToRgb. Every pixel of the rectangle takes two samples of the
 * luma of the picture, one of the row and column that its position falls on and one a half step
 * on, and two samples of the chroma, and the sum of each goes through tables that are twice as wide
 * as those of a picture that is not scaled. The positions of the columns and the rows are tables made
 * for the rectangle: a picture that is made larger repeats samples, one that is made smaller skips
 * them.
 *
 * A picture that is made smaller to more than half of its width takes one sample of the luma and of
 * the chroma for each pixel, at the start of the pixel, and no sharing of the chroma between pixels.
 */
class Yuv9Scaler {
public:
	Yuv9Scaler();

	/**
	 * Converts the planes.
	 *
	 * @param luma           The luma samples, one byte for each pixel of the picture.
	 * @param lumaPitch      The bytes from a row of it to the next.
	 * @param u              The blue chroma plane.
	 * @param v              The red chroma plane.
	 * @param chromaPitch    The bytes from a row of a chroma plane to the next.
	 * @param width          The size of the picture in pixels.
	 * @param height
	 * @param source         The part of the picture that is drawn.
	 * @param target         The rectangle that the part is drawn in.
	 * @param visible        The part of the target that is written.
	 * @param xScale         The horizontal scale, 16.16, positive.
	 * @param yScale         The vertical scale, 16.16, positive.
	 * @param quietsNumbers  The release moves the pixels of 32 bits as floating point numbers, which changes
	 *                       the ones that are not numbers (QuickTime 5.0.2).
	 * @param destination    The pixels of the visible part, 16 or 32 bits each, the first pixel
	 *                       being the corner of the visible part.
	 * @return false when nothing was written
	 */
	bool convert(const byte *luma, int lumaPitch, const byte *u, const byte *v, int chromaPitch, int width, int height,
		const Common::Rect &source, const Common::Rect &target, const Common::Rect &visible, int32 xScale, int32 yScale,
		bool quietsNumbers, Graphics::Surface &destination);

private:
	class Row;

	struct Position {
		int first;   // The offsets in bytes of the two samples of luma in a row, and the rows for the rows.
		int second;
	};

	// The levels of the sums of one or of two samples, and the contributions of the chroma values
	struct Tables {
		byte level[2][512];   // for components of 8 bits and for components of 5 bits
		int16 blueFromCb[512];
		int16 greenFromCb[512];
		int16 redFromCr[512];
		int16 greenFromCr[512];
		int low;
		int high;
	};

	// The rows of the planes that a row of pixels takes its samples from
	struct Rows {
		const byte *luma;
		const byte *lumaSecond;
		const byte *blue;
		const byte *red;
	};

	static void buildTables(Tables &tables, int shift);
	void buildColumns(int step, int start, int count, int minimum, int maximum, bool separate, int rounding);
	void buildEnlargedColumns(int step, int start, int count, int minimum, int maximum);
	void buildReducedColumns(int step, int start, int count, int minimum, int maximum, int rounding);
	void buildRows(int step, int start, int count, int minimum, int maximum);
	void widen(const byte *plane, int pitch, int columns, int rows, Common::Array<byte> &widened) const;

	Tables _single;      // for the sums of one sample
	Tables _double;      // for the sums of two samples
	LumaNoise _singleNoise;
	LumaNoise _doubleNoise;
	Common::Array<Position> _firstColumns;
	Common::Array<Position> _secondColumns;
	Common::Array<Position> _rowTable;
	Common::Array<byte> _widenedU;
	Common::Array<byte> _widenedV;
};

} // End of namespace QuickTime

#endif

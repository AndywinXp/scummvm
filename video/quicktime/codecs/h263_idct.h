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

#ifndef VIDEO_QUICKTIME_CODECS_H263_IDCT_H
#define VIDEO_QUICKTIME_CODECS_H263_IDCT_H

#include "common/scummsys.h"

#include "video/quicktime/codecs/h263_tables.h"

namespace QuickTime {

/**
 * The inverse transform of the H.263 decoder of QuickTime: the eight point
 * transform with factors of ten fractional bits, applied to the rows of a
 * block and then to its columns.
 *
 * The levels of a block go through the tables of the decoder, which hold the
 * factors of the transform: a coefficient is the reconstruction level of its
 * quantized level times 256, less a factor of the square root of a half for
 * each direction in which its frequency is the lowest.
 */
class H263Transform {
public:
	/**
	 * The one-dimensional transform of eight values, with the products cut to
	 * ten fractional bits one at a time.
	 */
	static void inverse8(const int32 in[8], int32 out[8]);

	/**
	 * Transforms a block.
	 *
	 * @param tables     The tables that turn a level into a coefficient.
	 * @param levels     The levels of the block in the order of its rows. The
	 *                   first one of a block that is not predicted is the DC
	 *                   level of the picture, from 1 to 254.
	 * @param quantizer  1 to 31.
	 * @param intra      Whether the block is not predicted.
	 * @param samples    Gets the 64 samples of the block, in the order of its rows.
	 * @param columnsFirst  Whether the columns are transformed before the rows, which rounds the
	 *                      samples a little differently.
	 */
	static void inverse(const H263Tables &tables, const int16 *levels, int quantizer, bool intra, int32 *samples, bool columnsFirst);

	/**
	 * The samples of a block that has the first coefficient only. They are all
	 * equal: the DC level of a block that is not predicted, a rounded value of
	 * the reconstruction level of the other blocks.
	 */
	static void dcOnly(int level, int quantizer, bool intra, int32 *samples);
};

} // End of namespace QuickTime

#endif

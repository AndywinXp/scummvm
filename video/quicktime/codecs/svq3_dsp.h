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

#ifndef VIDEO_QUICKTIME_CODECS_SVQ3_DSP_H
#define VIDEO_QUICKTIME_CODECS_SVQ3_DSP_H

#include "common/scummsys.h"

namespace QuickTime {

/**
 * @name Pixel kernels of the Sorenson Video 3 decoder
 *
 * Blocks of coefficients are 16 numbers in raster order, 4 per row. All
 * arithmetic that can overflow on damaged data is done on unsigned numbers.
 */
//@{

/**
 * The inverse transform of a 4x4 block, scaled down by 2^20.
 *
 * It replaces the coefficients by the residual.
 */
void svq3InverseTransform(int32 *block);

/**
 * The inverse transform of a block that only has a DC coefficient: every
 * residual is the same.
 */
void svq3InverseTransformDc(int32 *block);

/**
 * The inverse transform of the four DC coefficients of the 4x4 blocks of a chroma plane.
 *
 * The four results go to the first coefficient of the blocks, in raster order.
 *
 * @param blocks  The blocks, 16 numbers each.
 */
void svq3InverseChromaDc(const int32 *dc, int32 (*blocks)[16]);

/** Adds a block of residuals to 4x4 pixels, clipping the sums to 0 to 255. */
void svq3AddResidual(byte *dst, int stride, const int32 *residual);

/**
 * The filters of motion compensation: the pixel is copied or a weighted mean of
 * its neighbours.
 */
enum Svq3Filter {
	kSvq3FilterCopy,
	kSvq3FilterHalfH,    // Half way to the pixel on the right.
	kSvq3FilterHalfV,    // Half way to the pixel below.
	kSvq3FilterHalfHV,   // Half way in both directions.
	kSvq3FilterThird10,  // A third of the way to the right, and so on for the others.
	kSvq3FilterThird20,
	kSvq3FilterThird01,
	kSvq3FilterThird11,
	kSvq3FilterThird21,
	kSvq3FilterThird02,
	kSvq3FilterThird12,
	kSvq3FilterThird22
};

/**
 * The filter for a position between pixels.
 *
 * @param fractionX  The distance to the right in units of 1 / @p divisions of a pixel.
 * @param fractionY  The distance below.
 * @param divisions  2 for half pixel vectors, 3 for third pixel vectors.
 */
Svq3Filter svq3FilterAt(int fractionX, int fractionY, int divisions);

/**
 * Predicts a block from a reference plane.
 *
 * The filters read one pixel past the block to the right and below, which the
 * caller has to provide.
 */
void svq3Interpolate(const byte *src, int srcStride, byte *dst, int dstStride, int width, int height, Svq3Filter filter);

/**
 * Predicts a 4x4 block from the pixels around it.
 *
 * @param block      The first pixel of the block, in a plane that holds the blocks above and to the
 *                   left.
 * @param mode       0 DC, 1 vertical, 2 horizontal, 3 and 4 two diagonal modes.
 * @param haveLeft   Whether the block to the left has been decoded.
 * @param haveAbove  The same for the block above.
 * @return false when the mode needs pixels that are not there.
 */
bool svq3PredictIntra4x4(byte *block, int stride, int mode, bool haveLeft, bool haveAbove);

/**
 * Predicts a 16x16 block.
 *
 * @param mode  0 DC, 1 vertical, 2 horizontal, 3 plane.
 * @return false when the mode needs pixels that are not there.
 */
bool svq3PredictIntra16x16(byte *block, int stride, int mode, bool haveLeft, bool haveAbove);

/**
 * Predicts the 8x8 block of a chroma plane: every 4x4 quarter gets the mean of
 * the pixels next to it.
 */
void svq3PredictChromaDc(byte *block, int stride, bool haveLeft, bool haveAbove);

/**
 * Smooths the edges between blocks of a picture that was coded without prediction from another one.
 *
 * Every edge between columns 4k + 3 and 4k + 4 and between rows 4k + 3 and
 * 4k + 4 moves its two pixels towards each other.
 *
 * @param quantizer  The quantizer index; indexes below 11 do not filter.
 */
void svq3DeblockPlane(byte *plane, int width, int height, int stride, int quantizer);

//@}

} // End of namespace QuickTime

#endif

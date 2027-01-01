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

#ifndef VIDEO_QUICKTIME_VR_WARP_KERNELS_H
#define VIDEO_QUICKTIME_VR_WARP_KERNELS_H

#include "common/scummsys.h"

#include "video/quicktime/vr/tiles.h"

/**
 * @file
 * The loops that copy and blend the pixels of the panorama warps, one set for
 * every pixel layout.
 *
 * The arithmetic that mixes pixels works on them as the little endian words
 * of memory and keeps the masks and the rounding of the original, which are
 * not always the exact mean of every channel: the first byte of a 32-bit
 * pixel loses a carry, some blends drop the byte of the alpha channel, and
 * the last pixel of an averaged 24-bit row takes its third byte from the
 * second. The pictures have to be the original's.
 *
 * A pixel is written with exactly the bytes that it has. The original wrote
 * one byte more for a 24-bit pixel, so that with rows following one another
 * it changed the first byte of the next row; that is not reproduced.
 */

namespace QuickTimeVr {

/**
 * The loops of the column warp. A pixel is read from a row of source pixels at
 * the position (position + k * step) >> 16 for k = 0, 1, ..., a 16.16 number
 * of which the bit 15, the half pixel, makes a blending loop mix the pixel with
 * the next one.
 *
 * Every loop writes `count` pixels, `destinationStride` bytes apart.
 */
struct ColumnKernels {
	int bytes;   // The bytes of a pixel.
	bool blends; // Whether the blending loops blend: those of the indexed layout copy.

	/**
	 * Copy the nearest pixel.
	 */
	void (*row)(uint32 count, const byte *source, uint32 position, int32 step, byte *destination, int32 destinationStride);

	/**
	 * Copy the pixel, or mix it with the next one where the half pixel bit is
	 * set.
	 */
	void (*rowBlend)(uint32 count, const byte *source, uint32 position, int32 step, byte *destination, int32 destinationStride);

	/**
	 * Draw two columns in one go, the second right of the first. Both read their
	 * pixels at the position and the step of the first column.
	 */
	void (*pairShared)(uint32 count, const byte *sourceA, const byte *sourceB, uint32 position, int32 step, byte *destination, int32 destinationStride);

	/**
	 * Draw two columns of nearest pixels, each at its own position and step.
	 */
	void (*pair)(uint32 count, const byte *sourceA, uint32 positionA, int32 stepA, const byte *sourceB, uint32 positionB, int32 stepB,
	             byte *destination, int32 destinationStride);

	/**
	 * Draw two columns of blended pixels, each at its own position and step.
	 */
	void (*pairBlend)(uint32 count, const byte *sourceA, uint32 positionA, int32 stepA, const byte *sourceB, uint32 positionB, int32 stepB,
	                  byte *destination, int32 destinationStride);

	/**
	 * Mix two rows of pixels into a third, which the loops above then read.
	 */
	void (*average)(int32 count, const byte *rowA, const byte *rowB, byte *destination);
};

/**
 * The loops of a layout of the column warp.
 *
 * @return the loops, 0 for a layout that the column warp does not draw
 */
const ColumnKernels *columnKernels(PixelKind kind);

/**
 * A run of pixels of a row of the quad warp whose positions in the canvas
 * follow two quadratic polynomials in 14.18 fixed point, advanced by forward
 * differences: pixel k is at x + k * dx + k * (k - 1) / 2 * ddx, and the same
 * for y.
 */
struct QuadSpan {
	int32 count;
	int32 x;
	int32 dx;
	int32 ddx;
	int32 y;
	int32 dy;
	int32 ddy;
};

/**
 * What the quad warp draws a row of the picture from: the spans of the part of
 * it before the pan wraps around the end of the canvas and of the part after,
 * one after the other.
 */
struct QuadRow {
	enum {
		kMaxSpans = 19
	};

	int32 spanCount[2];        // How many spans there are in each part.
	QuadSpan spans[kMaxSpans];
	int32 columnOffset[2];     // The column of the canvas that x = 0 is at, for each part.
};

/**
 * A row of the picture of the linear warp: its pixels read the canvas at
 * positions a step apart, in 16.16 fixed point.
 */
struct LinearRow {
	int32 x;             // The position along the row of the canvas of the first pixel.
	int32 y;             // The position across the rows of the canvas.
	uint32 dx;           // The step along the row.
	uint32 firstLength;  // The pixels before the pan wraps.
	uint32 secondLength; // The pixels after it, which read the canvas one width to the left.
	int32 canvasWidth;   // The width that the pan wraps at, in pixels.
	int32 columnOffset[2]; // Added to the column of the pixels of each part when the canvas is wider than that.
};

/**
 * How well the quad warp samples the canvas: copy the nearest pixel, average
 * the pixels of the half pixel that the position is in, or blend the four pixels
 * around it by sixteenths.
 */
enum QuadLevel {
	kLevelNearest = 0,
	kLevelAverage = 1,
	kLevelBlend = 2
};

/**
 * The loops of a layout of the quad warp: for each level of QuadLevel one that
 * draws a row of the picture from spans and one that draws it from a step.
 */
struct QuadKernels {
	int bytes; // The bytes of a pixel.

	void (*perspective[3])(const QuadRow &row, const byte *canvas, int32 canvasRowBytes, byte *destination);
	void (*linear[3])(const LinearRow &row, const byte *canvas, int32 canvasRowBytes, byte *destination);

	/**
	 * Blend the pixel at `pixels` with the ones to its right and below it, by
	 * sixteenths of the way to them, and write the result to `destination`.
	 *
	 * @param weightX      0 to 15, how far to the next pixel.
	 * @param weightY      0 to 15, how far to the next row. The row below is not
	 *                     read when it is 0.
	 * @param pixels       The pixel at the top left of the four.
	 * @param rowBytes     The distance between two rows.
	 */
	void (*blend)(int32 weightX, int32 weightY, const byte *pixels, int32 rowBytes, byte *destination);

	/**
	 * Write the pixel of a quadrant of the half pixel grid to `destination`:
	 * the pixel at `pixels`, the mean of it and the one to its right, of it and
	 * the one below, or of the four.
	 *
	 * @param quadrant  Bit 0 is set for the right half and bit 1 for the lower.
	 */
	void (*average)(const byte *pixels, int32 rowBytes, int32 quadrant, byte *destination);
};

/**
 * The loops of a layout of the quad warp.
 *
 * @return the loops, 0 for none
 */
const QuadKernels *quadKernels(PixelKind kind);

/**
 * Divide the product of two numbers by 65536, rounding half away from zero.
 *
 * @return the result, -1 when it does not fit in 32 bits
 */
int32 multiplyDivide16(int32 number, int32 numerator);

} // End of namespace QuickTimeVr

#endif

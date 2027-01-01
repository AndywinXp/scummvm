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

#ifndef VIDEO_QUICKTIME_MODERN_SMPTE_WIPES_H
#define VIDEO_QUICKTIME_MODERN_SMPTE_WIPES_H

#include "common/scummsys.h"

#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * The shapes of the SMPTE wipes. Each builder writes the outline of the part of a rectangle that
 * the second picture covers at a given percentage, as a path in 16.16 numbers: the number of
 * contours, then for each contour its number of points, one word of flags for every 32 points
 * (a set bit marks a point off the curve) and the points as pairs of x and y.
 *
 * The builders take the rectangle in 16.16 numbers and the draw mode that the shape is made
 * for: 1 for the border (an open outline), 4 for the filled shape. A builder may change the
 * mode, to 2 or 3 when the outline it made is closed. The return value is the number of words
 * written.
 */
namespace SmpteWipes {

/** The numbers that a path may need: the most the biggest rectangle makes. */
static const int kPathWords = 2048;

struct LineSegment {
	int32 x1, y1, x2, y2;
};

// The families of wipes: bars (1 to 74), iris (101 to 131), clock (201 to 264) and matrix (301 to 353)
int32 buildBarWipePath(QuickTime::Version version, int32 rectLeft, int32 rectTop, int32 rectRight, int32 rectBottom, int32 wipeID, int32 *mode,
	QuickTime::Fixed percent, int32 *path);
int32 buildIrisWipePath(QuickTime::Version version, int32 rectLeft, int32 rectTop, int32 rectRight, int32 rectBottom, int32 wipeID, int32 *mode,
	QuickTime::Fixed percent, int32 *path);
int32 buildClockWipePath(QuickTime::Version version, int32 rectLeft, int32 rectTop, int32 rectRight, int32 rectBottom, int32 wipeID, int32 *mode,
	QuickTime::Fixed percent, int32 *path);
int32 buildMatrixWipePath(QuickTime::Version version, int32 rectLeft, int32 rectTop, int32 rectRight, int32 rectBottom, int32 wipeID, int32 *mode,
	QuickTime::Fixed percent, int32 *path);

/** The spiral shapes that the matrix wipes use. */
int32 buildSpiralWipePath(QuickTime::Version version, int32 *path, int16 index, int32 wipeID, int32 *mode, int32 rectLeft, int32 rectTop,
	int32 rectRight, int32 rectBottom, QuickTime::Fixed percent);

/**
 * The path of a wipe: a rectangle or nothing at the ends of the range, else the shape of the wipe.
 *
 * @return how many words of the path were written; 0 for a wipe that does not exist
 */
int32 buildWipePath(QuickTime::Version version, int32 wipeID, int32 *mode, QuickTime::Fixed percent, int32 left, int32 top, int32 right,
	int32 bottom, int32 *path, uint32 *seed);

/**
 * Pick a wipe for the random wipe numbers: 409 is any of the wipes and 501 to 504 any of those of
 * one family.
 *
 * @param seed   The state of the random sequence of the effect.
 * @param group  0 for any wipe, else 501, 502, 503 or 504.
 */
int32 pickRandomWipeID(QuickTime::Version version, uint32 *seed, int16 group);

// The arithmetic of the wipe shapes
int32 multiplyDivide(int32 first, int32 second, int32 divisor);
int32 fractMultiply(int32 first, int32 second);
int32 fractDivide(int32 dividend, int32 divisor);
int32 fracSin(int32 radians);
int32 fracCos(int32 radians);
QuickTime::Fixed x2Fix(double value);
double fix2Double(QuickTime::Fixed value);
uint32 compSquareRoot(uint64 value);
void blockMove(const int32 *from, int32 *to, uint32 bytes);

int16 intersectLines(const LineSegment *first, const LineSegment *second, int32 *intersection);
QuickTime::Fixed scaledDistance(QuickTime::Fixed dx, QuickTime::Fixed dy, QuickTime::Fixed scale);
uint8 isRectCorner(const int32 *point, int32 rectLeft, int32 rectTop, int32 rectRight, int32 rectBottom);
uint8 isOnRectEdgeLine(const int32 *point, int32 rectLeft, int32 rectTop, int32 rectRight, int32 rectBottom);

} // End of namespace SmpteWipes

} // End of namespace QuickTimeModern

#endif

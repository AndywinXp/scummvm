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

#ifndef VIDEO_QUICKTIME_LEGACY_GEOMETRY_H
#define VIDEO_QUICKTIME_LEGACY_GEOMETRY_H

#include "common/rect.h"

#include "video/quicktime/legacy/fixmath.h"
#include "video/quicktime/types.h"

namespace QuickTimeLegacy {

/**
 * Where a track sits in the movie box.
 *
 * The original stores the box of a track as 16.16 fractions of the movie box,
 * so that SetMovieBox moves and scales every visual track in proportion, each
 * with its own rounding. The rounding decides the pixels of a scaled playback.
 * The fractions of a rectangle are the position of its edges in the base:
 * 0x10000 is the right or bottom edge of the base.
 */
struct RectFractions {
	QuickTime::Fixed left;
	QuickTime::Fixed right;
	QuickTime::Fixed top;
	QuickTime::Fixed bottom;
	RectFractions() : left(0), right(0), top(0), bottom(0) {}
};

/**
 * Compute the fractions of @p base that @p rect covers.
 *
 * A direction in which the base has no extent gets the fractions 0.
 *
 * @param out   Receives the fractions; it is not touched when @p rect is empty.
 * @return False for an empty @p rect (right <= left or bottom <= top).
 */
bool fractionsOf(RectFractions &out, const Common::Rect &base, const Common::Rect &rect, const FixMath &math);

/**
 * Return the rectangle that the fractions make of a base.
 *
 * Every edge is the base origin plus the base extent times the fraction,
 * rounded half up. The rectangle can be inverted when the fractions are.
 */
Common::Rect rectOfFractions(const Common::Rect &base, const RectFractions &fractions, const FixMath &math);

/**
 * Concatenate two matrices.
 *
 * A point goes through @p first and then through @p second. The cells that hold
 * 16.16 numbers use the product rounded half up, the third column (2.30) the
 * product of a 16.16 number and a 2.30 one. @p out may be one of the sources.
 */
void concatMatrix(QuickTime::Matrix &out, const QuickTime::Matrix &first, const QuickTime::Matrix &second, const FixMath &math);

/**
 * Build the matrix that the box of a track is made from.
 *
 * Its first row is the corner (0, 0) and its second row the corner (@p width,
 * @p height) of the track, both placed by @p trackMatrix; the third row is the
 * translation of @p trackMatrix.
 *
 * @param width   The track width of the header, 16.16.
 * @param height  The track height of the header, 16.16.
 */
void trackCornersMatrix(QuickTime::Matrix &out, QuickTime::Fixed width, QuickTime::Fixed height, const QuickTime::Matrix &trackMatrix,
		const FixMath &math);

/**
 * Return the box of a track in the movie.
 *
 * The corners of @p trackCorners (see trackCornersMatrix()) are placed by
 * @p movieMatrix. The left and top edges are the placed first corner rounded to
 * integers; the right and bottom edges are those plus the placed extent between
 * the two corners, rounded. A flipped or rotated track gives an inverted
 * rectangle (right < left or bottom < top): the legacy releases cannot draw it.
 */
Common::Rect transformedBox(const QuickTime::Matrix &trackCorners, const QuickTime::Matrix &movieMatrix, const FixMath &math);

/**
 * Return the box of a track in the movie, from the values of the header of the
 * track and of the movie.
 *
 * This is trackCornersMatrix() followed by transformedBox().
 *
 * @param width        The track width of the header, 16.16.
 * @param height       The track height of the header, 16.16.
 */
Common::Rect trackBox(QuickTime::Fixed width, QuickTime::Fixed height, const QuickTime::Matrix &trackMatrix,
		const QuickTime::Matrix &movieMatrix, const FixMath &math);

/**
 * Return the smallest rectangle that holds two boxes, as the union of
 * rectangles of the original does: an empty box takes no part, and the union of
 * two empty boxes is the rectangle (0, 0, 0, 0).
 */
Common::Rect unionOfBoxes(const Common::Rect &first, const Common::Rect &second);

/**
 * Return a box grown so that it holds a point.
 *
 * The left or the right edge moves to @p x when the point lies outside, the top
 * or the bottom edge to @p y. The right and bottom edges are not part of the
 * box: a point on them is inside.
 */
Common::Rect boxIncludingPoint(const Common::Rect &box, int x, int y);

} // End of namespace QuickTimeLegacy

#endif

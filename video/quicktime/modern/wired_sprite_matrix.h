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

#ifndef VIDEO_QUICKTIME_MODERN_WIRED_SPRITE_MATRIX_H
#define VIDEO_QUICKTIME_MODERN_WIRED_SPRITE_MATRIX_H

#include "video/quicktime/types.h"

namespace QuickTimeModern {

// The matrices that QuickTime 3.0 builds for the action that places a sprite on four points. A shape
// is a number of points, from 0 to 4, followed by their x and y as 16.16 numbers; the numbers after
// the points that the shape has are not read.

/** The length of the first edge of a shape and how far its last point is from that edge, as the scales of the matrices below. */
void wiredGeometryScaleFactors(const QuickTime::Fixed *geometry, QuickTime::Fixed factors[2]);

/** The matrix that moves by a point. */
void wiredTranslationMatrix(const QuickTime::Fixed point[2], QuickTime::Matrix &matrix);

/** The matrix of the frame that two points give, divided by the scale. */
void wiredScaleMatrixFromPointPair(const QuickTime::Fixed points[4], QuickTime::Matrix &matrix, QuickTime::Fixed scale);

/** The matrix of the frame that three points give, divided by the scales of its two edges. */
void wiredAffineMatrixFromThreePoints(const QuickTime::Fixed points[6], QuickTime::Matrix &matrix, QuickTime::Fixed horizontalScale, QuickTime::Fixed verticalScale);

/** The matrix of the frame that four points give, with the perspective that their positions say. */
void wiredPerspectiveMatrixFromFourPoints(const QuickTime::Fixed points[8], QuickTime::Matrix &matrix, QuickTime::Fixed horizontalScale, QuickTime::Fixed verticalScale);

/**
 * The matrix that takes the points of the source shape to the points of the target shape: the
 * inverse of the frame of the source and then the frame of the target. The kind of frame is the
 * number of points of the source.
 */
void wiredMatrixFromGeometry(const QuickTime::Fixed *source, const QuickTime::Fixed *target, QuickTime::Matrix &matrix);

/**
 * Rotate a matrix by an angle in degrees, about the origin: the point goes through the matrix and then
 * is turned. The angle is a 16.16 number of degrees.
 */
void wiredRotateMatrix(QuickTime::Matrix &matrix, QuickTime::Fixed degrees);

} // End of namespace QuickTimeModern

#endif

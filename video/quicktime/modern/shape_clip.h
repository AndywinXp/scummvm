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

#ifndef VIDEO_QUICKTIME_MODERN_SHAPE_CLIP_H
#define VIDEO_QUICKTIME_MODERN_SHAPE_CLIP_H

#include "common/scummsys.h"

namespace QuickTimeModern {

/**
 * The clipping of the outline of a shape to a rectangle before it is filled. What is outside the
 * rectangle is replaced by lines along its border, so that the filled shape is what the
 * outline encloses inside the rectangle. All the numbers are 16.16; the rectangle is left,
 * top, right and bottom.
 */
namespace ShapeClip {

/** The most points that the clipping of a curve makes. */
static const int kCurvePoints = 13;

/**
 * The extreme value that a coordinate reaches along a curve whose control point is beyond its end
 * points.
 */
int32 curveExtreme(int32 p0, int32 p1, int32 p2);

/**
 * Clip a line.
 *
 * @param line    The start and end points: x, y, x, y.
 * @param output  Receives the points of the polyline that replaces the line (at most 5).
 * @param clip    The rectangle.
 * @return how many lines the polyline has
 */
int clipLine(const int32 line[4], int32 *output, const int32 clip[4]);

/**
 * Clip a curve of one control point.
 *
 * @param curve   The start point, the control point and the end point: x, y for each.
 * @param clip    The rectangle.
 * @param mask    Receives a bit for each point of the output, from the top bit, set for the
 *                points off the curve: the output is lines and curves between them.
 * @param output  Receives the points (at most kCurvePoints).
 * @return how many points the output has
 */
int clipCurve(const int32 curve[6], const int32 clip[4], int32 *mask, int32 *output);

} // End of namespace ShapeClip

} // End of namespace QuickTimeModern

#endif

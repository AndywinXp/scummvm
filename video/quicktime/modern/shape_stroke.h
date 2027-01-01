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

#ifndef VIDEO_QUICKTIME_MODERN_SHAPE_STROKE_H
#define VIDEO_QUICKTIME_MODERN_SHAPE_STROKE_H

#include "common/array.h"

#include "video/quicktime/types.h"

namespace QuickTimeModern {

namespace ShapeStroke {

/**
 * The outline of the line that a pen of a width draws along a path, as a path that is filled with
 * the winding rule: for an open contour the outline that goes along its left side and comes back
 * along its right side, for a closed one the two sides as two contours. The corners are mitred
 * up to the limit and bevelled beyond it; the ends are flat.
 *
 * @param path       The path (see PathFiller) of 16.16 numbers.
 * @param words      How many words it has.
 * @param closed     Whether the contours of the path are closed.
 * @param penWidth   The width of the pen, 16.16.
 * @param outline    Receives the path of the line.
 * @return whether there is an outline
 */
bool strokePath(const int32 *path, uint32 words, bool closed, QuickTime::Fixed penWidth, Common::Array<int32> &outline);

/**
 * The same outline for a pen with a limit for the mitre of its corners and, if asked, round corners.
 *
 * @param miterLimit  How many widths of the pen a mitre may reach (16.16).
 * @param roundJoins  Whether the corners are round (else mitred, then bevelled).
 */
bool strokePath(const int32 *path, uint32 words, bool closed, QuickTime::Fixed penWidth, QuickTime::Fixed miterLimit, bool roundJoins,
	Common::Array<int32> &outline);

} // End of namespace ShapeStroke

} // End of namespace QuickTimeModern

#endif

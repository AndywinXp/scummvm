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

#ifndef VIDEO_QUICKTIME_COMMON_GX_PATH_H
#define VIDEO_QUICKTIME_COMMON_GX_PATH_H

#include "common/array.h"

#include "video/quicktime/types.h"

namespace QuickTime {

/**
 * A QuickDraw GX path: contours of points that are lines or quadratic curves.
 *
 * The path is kept as it is stored in a movie, a stream of big endian 32 bit
 * numbers: the number of contours, then for each contour the number of points,
 * the flag words (one bit for each point, the first point in the top bit of the
 * first word; a set bit is a control point of a curve) and the points as pairs of
 * 16.16 numbers. Two control points in a row have an implied point halfway
 * between them. A contour whose last point is the first one is closed.
 *
 * The measures are the ones of the original, which computes in double precision
 * and rounds every step, and the releases differ in the length of a curve and in
 * the way the first point of a contour is recognised.
 */
class GxPath {
public:
	/** The pieces that walk() finds, in the order of the path. */
	class Visitor {
	public:
		virtual ~Visitor() {}

		/**
		 * A contour starts.
		 *
		 * @param point  x and y.
		 * @return true to stop the walk
		 */
		virtual bool moveTo(const Fixed point[2]) = 0;

		/** A line to a point; true stops the walk. */
		virtual bool lineTo(const Fixed point[2]) = 0;

		/**
		 * A quadratic curve.
		 *
		 * @param curve  The start, the control point and the end, as x and y each.
		 * @return true to stop the walk
		 */
		virtual bool curveTo(const Fixed curve[6]) = 0;
	};

	explicit GxPath(Version version);

	/** Take the path from the bytes of a movie. */
	void load(const byte *data, uint32 size);

	/** Whether load() has been called. */
	bool isLoaded() const { return _loaded; }

	/** The number of points of the first contour, 0 for a path without one. */
	uint32 pointCount() const;

	/**
	 * A point of the first contour.
	 *
	 * @param index    The position of the point.
	 * @param point    Receives x and y.
	 * @param onCurve  Receives whether the point is on the curve and not a
	 *                 control point.
	 * @return false when the path has no such point; nothing is written
	 */
	bool point(uint32 index, Fixed point[2], bool &onCurve) const;

	/**
	 * The length of the whole path, a 16.16 number; 0 when it does not fit.
	 */
	Fixed length() const;

	/**
	 * The point at a distance along the path, and the direction of the path
	 * there as a vector of length 1.
	 *
	 * @param distance  16.16 units from the start.
	 * @param point     Receives x and y when the path is long enough.
	 * @param tangent   Receives the direction when the path is long enough and
	 *                  the piece has one.
	 * @return false when the path is shorter than the distance
	 */
	bool pointAtLength(Fixed distance, Fixed point[2], Fixed tangent[2]) const;

	/**
	 * Where the path has a given x (or y).
	 *
	 * @param coordinate    The value to look for.
	 * @param coordinateIsX  Whether it is an x, and the answer a y.
	 * @return the other coordinate of the first piece that holds the value, or
	 *         0x80000000 when none does
	 */
	uint32 findCoordinate(Fixed coordinate, bool coordinateIsX) const;

	/**
	 * Go over the contours piece by piece.
	 *
	 * @return true when the visitor stopped the walk
	 */
	bool walk(Visitor &visitor) const;

private:
	Version _version;
	bool _loaded;
	Common::Array<byte> _bytes;

	uint32 word(uint32 index) const;
	bool takeFlag(uint32 &flagWord, uint32 &mask) const;
	uint32 wordCount() const { return _bytes.size() / 4; }
};

} // End of namespace QuickTime

#endif

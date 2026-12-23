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

#ifndef GK3_BASE_RECT_H
#define GK3_BASE_RECT_H

#include "common/scummsys.h"

#include "gk3/base/point.h"

namespace Gk3 {

class Rect {
public:
	Rect() {}
	Rect(const Point *origin, const Point *size);
	Rect(int32 leftValue, int32 topValue, int32 rightValue, int32 bottomValue);

	bool operator!=(const Rect &other) const;
	Rect &operator-=(const Point &delta);

	void offset(int32 deltaX, int32 deltaY);
	Rect &offset(const Point *delta);
	Rect *offsetBy(Rect *out, const Point *delta) const;
	void centerOn(const Rect *target);
	void moveTo(const Point *position);
	bool moveInside(const Rect *bounds);
	void deflate(int32 deltaX, int32 deltaY);
	Point *getSize(Point *out) const;
	bool isNonEmpty() const;
	bool intersect(const Rect *first, const Rect *second);
	bool intersect(const Rect *other);
	Rect *intersection(const Rect *first, const Rect *second);
	Rect *unite(const Rect *other);
	Rect *unite(const Rect *first, const Rect *second);
	void getBorderRects(const Rect *inner, Rect *leftRect, Rect *topRect, Rect *rightRect, Rect *bottomRect) const;

	int32 left;
	int32 top;
	int32 right;
	int32 bottom;

	static const Rect zero;
};

} // End of namespace Gk3

#endif // GK3_BASE_RECT_H

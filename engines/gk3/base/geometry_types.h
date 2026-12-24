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

#ifndef GK3_BASE_GEOMETRY_TYPES_H
#define GK3_BASE_GEOMETRY_TYPES_H

#include "common/array.h"
#include "common/scummsys.h"

namespace Gk3 {

class Point {
public:
	static const int32 kInvalidCoordinate = 0xFFFF;

	Point() {}
	Point(int32 pointX, int32 pointY) : x(pointX), y(pointY) {}

	int32 x = 0;
	int32 y = 0;
};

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

	int32 left = 0;
	int32 top = 0;
	int32 right = 0;
	int32 bottom = 0;

	static const Rect zero;
};

class RectList {
public:
	RectList();
	~RectList();

	void clear();
	void removeAll();
	void add(const Rect *rect);
	void addAll(const RectList *other);
	bool intersects(const Rect *rect) const;
	Rect *getBounds(Rect *out) const;
	bool clip(const Rect *region, RectList *out) const;

	uint32 getCount() const { return _rects.size(); }
	const Rect &getRect(uint32 index) const { return _rects[index]; }

private:
	Common::Array<Rect> _rects;
};

} // End of namespace Gk3

#endif // GK3_BASE_GEOMETRY_TYPES_H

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

#include "common/util.h"

#include "gk3/base/rect.h"

namespace Gk3 {

const Rect Rect::zero(0, 0, 0, 0);

Rect::Rect(const Point *origin, const Point *size) {
	left = origin->x;
	right = left + size->x;
	top = origin->y;
	bottom = top + size->y;
}

Rect::Rect(int32 leftValue, int32 topValue, int32 rightValue, int32 bottomValue) {
	left = leftValue;
	top = topValue;
	right = rightValue;
	bottom = bottomValue;
}

bool Rect::operator!=(const Rect &other) const {
	return !(left == other.left && top == other.top && right == other.right && bottom == other.bottom);
}

Rect &Rect::operator-=(const Point &delta) {
	left -= delta.x;
	right -= delta.x;
	top -= delta.y;
	bottom -= delta.y;
	return *this;
}

void Rect::offset(int32 deltaX, int32 deltaY) {
	left += deltaX;
	top += deltaY;
	right += deltaX;
	bottom += deltaY;
}

Rect &Rect::offset(const Point *delta) {
	int32 deltaY = delta->y;
	int32 deltaX = delta->x;

	left += deltaX;
	top += deltaY;
	right += deltaX;
	bottom += deltaY;
	return *this;
}

Rect *Rect::offsetBy(Rect *out, const Point *delta) const {
	Rect result = *this;

	result.left += delta->x;
	result.right += delta->x;
	result.top += delta->y;
	result.bottom += delta->y;
	*out = result;
	return out;
}

void Rect::centerOn(const Rect *target) {
	int32 centerX = (left + right) / 2;
	int32 centerY = (top + bottom) / 2;
	Point delta((target->left + target->right) / 2 - centerX, (target->top + target->bottom) / 2 - centerY);

	offset(&delta);
}

void Rect::moveTo(const Point *position) {
	right += position->x - left;
	left = position->x;
	bottom += position->y - top;
	top = position->y;
}

bool Rect::moveInside(const Rect *bounds) {
	int32 shift;

	if (left >= bounds->left) {
		if (bounds->top <= top && right <= bounds->right && bottom <= bounds->bottom)
			return false;

		if (right > bounds->right) {
			shift = bounds->right - right;
			left += shift;
			right += shift;
		}
	} else {
		shift = bounds->left - left;
		left += shift;
		right += shift;
	}

	if (top < bounds->top) {
		shift = bounds->top - top;
		top += shift;
		bottom += shift;
	} else if (bottom > bounds->bottom) {
		shift = bounds->bottom - bottom;
		top += shift;
		bottom += shift;
	}

	return true;
}

void Rect::deflate(int32 deltaX, int32 deltaY) {
	top += deltaY;
	bottom -= deltaY;
	left += deltaX;
	right -= deltaX;
}

Point *Rect::getSize(Point *out) const {
	int32 height = bottom - top;

	out->x = right - left;
	out->y = height;
	return out;
}

bool Rect::isNonEmpty() const {
	return left < right && top < bottom;
}

bool Rect::intersect(const Rect *first, const Rect *second) {
	left = MAX(first->left, second->left);
	top = MAX(first->top, second->top);
	right = MIN(first->right, second->right);
	bottom = MIN(first->bottom, second->bottom);
	return left < right && top < bottom;
}

bool Rect::intersect(const Rect *other) {
	left = MAX(left, other->left);
	top = MAX(top, other->top);
	right = MIN(right, other->right);
	bottom = MIN(bottom, other->bottom);
	return left < right && top < bottom;
}

Rect *Rect::intersection(const Rect *first, const Rect *second) {
	left = MAX(first->left, second->left);
	top = MAX(first->top, second->top);
	right = MIN(first->right, second->right);
	bottom = MIN(first->bottom, second->bottom);
	if (!(left < right) || top >= bottom) {
		left = 0;
		top = 0;
		right = 0;
		bottom = 0;
	}

	return this;
}

Rect *Rect::unite(const Rect *other) {
	left = MIN(left, other->left);
	top = MIN(top, other->top);
	right = MAX(right, other->right);
	bottom = MAX(bottom, other->bottom);
	return this;
}

Rect *Rect::unite(const Rect *first, const Rect *second) {
	left = MIN(first->left, second->left);
	top = MIN(first->top, second->top);
	right = MAX(first->right, second->right);
	bottom = MAX(first->bottom, second->bottom);
	return this;
}

void Rect::getBorderRects(const Rect *inner, Rect *leftRect, Rect *topRect, Rect *rightRect, Rect *bottomRect) const {
	const Rect outer = *this;
	const Rect hole = *inner;
	if (hole.left - outer.left > 0)
		*leftRect = Rect(outer.left, hole.top, hole.left, hole.bottom);
	else
		*leftRect = zero;

	if (outer.right - hole.right > 0)
		*rightRect = Rect(hole.right, hole.top, outer.right, hole.bottom);
	else
		*rightRect = zero;

	if (hole.top - outer.top > 0)
		*topRect = Rect(outer.left, outer.top, outer.right, hole.top);
	else
		*topRect = zero;

	if (outer.bottom - hole.bottom > 0)
		*bottomRect = Rect(outer.left, hole.bottom, outer.right, outer.bottom);
	else
		*bottomRect = zero;
}

} // End of namespace Gk3

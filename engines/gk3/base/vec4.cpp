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

#include "gk3/base/vec4.h"

namespace Gk3 {

const Vec4 Vec4::zero = { 0.0f, 0.0f, 0.0f, 0.0f };
const Vec4 Vec4::invalid = { 2147483648.0f, 2147483648.0f, 2147483648.0f, 2147483648.0f };

void Vec4::sortCorners() {
	if (minX > maxX) {
		float previous = minX;
		minX = maxX;
		maxX = previous;
	}

	if (minY > maxY) {
		float previous = minY;
		minY = maxY;
		maxY = previous;
	}
}

Vec2 Vec4::getCenter() const {
	Vec2 result;

	result.x = (maxX - minX) * 0.5f + minX;
	result.y = (minY - maxY) * 0.5f + maxY;
	return result;
}

Vec2 Vec4::center() const {
	return getCenter();
}

void Vec4::scaleAboutCenter(float scale) {
	Vec2 middle = center();
	float halfWidth = (middle.x - minX) * scale;
	float halfHeight = (middle.y - minY) * scale;

	minX = middle.x - halfWidth;
	minY = middle.y - halfHeight;
	maxX = middle.x + halfWidth;
	maxY = middle.y + halfHeight;
}

bool Vec4::contains(const Vec2 *point) const {
	return point->x >= minX && point->x <= maxX && point->y >= minY && point->y <= maxY;
}

bool Vec4::containsXZ(const float *point) const {
	return point[0] >= minX && point[0] <= maxX && point[2] >= minY && point[2] <= maxY;
}

Vec4 Vec4::operator*(float scale) const {
	Vec4 result;

	result.minX = scale * minX;
	result.minY = scale * minY;
	result.maxX = scale * maxX;
	result.maxY = scale * maxY;
	return result;
}

void Vec4::clampPointToRegion(const Vec2 *point, Vec2 *out) const {
	*out = *point;

	if (point->x >= minX) {
		if (point->x > maxX)
			out->x = maxX;
	} else {
		out->x = minX;
	}

	if (point->y >= maxY) {
		if (point->y > minY)
			out->y = minY;
	} else {
		out->y = maxY;
	}
}

bool Vec4::listContains(const Common::Array<Vec4> &list, const Vec2 *point) {
	for (uint32 i = 0; i < list.size(); i++) {
		if (list[i].contains(point))
			return true;
	}

	return false;
}

} // End of namespace Gk3

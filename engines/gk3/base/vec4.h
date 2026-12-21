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

#ifndef GK3_BASE_VEC4_H
#define GK3_BASE_VEC4_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/vec2.h"

namespace Gk3 {

class Vec4 {
public:
	void sortCorners();
	Vec2 getCenter() const;
	Vec2 center() const;
	void scaleAboutCenter(float scale);
	bool contains(const Vec2 *point) const;
	bool containsXZ(const float *point) const;
	Vec4 operator*(float scale) const;
	void clampPointToRegion(const Vec2 *point, Vec2 *out) const;

	static bool listContains(const Common::Array<Vec4> &list, const Vec2 *point);

	float minX;
	float minY;
	float maxX;
	float maxY;

	static const Vec4 zero;
	static const Vec4 invalid;
};

} // End of namespace Gk3

#endif // GK3_BASE_VEC4_H

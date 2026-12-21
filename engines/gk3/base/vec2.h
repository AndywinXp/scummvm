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

#ifndef GK3_BASE_VEC2_H
#define GK3_BASE_VEC2_H

#include "common/scummsys.h"

namespace Gk3 {

class Vec2 {
public:
	bool isApproxEqual(const Vec2 *other) const;
	bool isNear(const Vec2 *other, float distance) const;
	float length() const;
	float headingTo(const Vec2 *other) const;
	float distanceTo(const Vec2 *other) const;
	float distanceSquared(const Vec2 *other) const;
	void normalize();
	float getHeading() const;

	static double crtAcos(float value);

	float x;
	float y;

	static const Vec2 zero;
	static const Vec2 one;
	static const Vec2 invalid;
};

} // End of namespace Gk3

#endif // GK3_BASE_VEC2_H

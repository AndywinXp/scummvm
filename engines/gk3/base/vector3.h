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

#ifndef GK3_BASE_VECTOR3_H
#define GK3_BASE_VECTOR3_H

#include "common/scummsys.h"

namespace Gk3 {

class Vector3 {
public:
	Vector3() {}
	explicit Vector3(float value);
	Vector3(float xValue, float yValue, float zValue);
	Vector3(int32 xValue, int32 yValue, int32 zValue);

	float *negated(float *out) const;
	float headingTo(const float *target) const;
	double length() const;
	float lengthSquared() const;
	double distanceTo(const float *other) const;
	float distanceSquaredTo(const float *other) const;
	bool approxEquals(const float *other) const;
	float *midpointOfPair(float *out) const;
	float *spanOfPair(float *out) const;
	float getPitch() const;
	float getYaw() const;
	void normalize();
	float yawTo(const float *target, float minDistance) const;
	float pitchTo(const float *target, float minDistance) const;

	static float *add(float *out, const float *first, const float *second);
	static float *add(float *out, const float *vector, float value);
	static float *subtract(float *out, const float *first, const float *second);
	static float *multiply(float *out, const float *first, const float *second);
	static float *multiply(float *out, const float *vector, float value);
	static float *divide(float *out, const float *vector, float value);
	static float *cross(float *out, const float *first, const float *second);
	static float *normalizeAngles(float *out, float first, float second, float third);
	static double wrapAngle(float angle);

	float x;
	float y;
	float z;
};

} // End of namespace Gk3

#endif // GK3_BASE_VECTOR3_H

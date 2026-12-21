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

#include "gk3/base/vec2.h"

namespace Gk3 {

static const double kApproxEqualTolerance = 0.0000009999999974752427;
static const float kTwoPi = 6.2831855f;

const Vec2 Vec2::zero = { 0.0f, 0.0f };
const Vec2 Vec2::one = { 1.0f, 1.0f };
const Vec2 Vec2::invalid = { 2147483648.0f, 2147483648.0f };

bool Vec2::isApproxEqual(const Vec2 *other) const {
	return fabs(x - other->x) < kApproxEqualTolerance && fabs(y - other->y) < kApproxEqualTolerance;
}

bool Vec2::isNear(const Vec2 *other, float distance) const {
	return distance > fabs(x - other->x) && distance > fabs(y - other->y);
}

float Vec2::length() const {
	return sqrtf(x * x + y * y);
}

float Vec2::headingTo(const Vec2 *other) const {
	Vec2 direction;

	direction.x = other->x - x;
	direction.y = other->y - y;
	direction.normalize();
	return direction.getHeading();
}

float Vec2::distanceTo(const Vec2 *other) const {
	Vec2 delta;

	delta.x = x - other->x;
	delta.y = y - other->y;
	return delta.length();
}

float Vec2::distanceSquared(const Vec2 *other) const {
	float deltaX = x - other->x;
	float deltaY = y - other->y;
	return deltaX * deltaX + deltaY * deltaY;
}

void Vec2::normalize() {
	float magnitude = sqrtf(x * x + y * y);
	if (magnitude != 0.0f) {
		x = 1.0f / magnitude * x;
		y = 1.0f / magnitude * y;
	}
}

double Vec2::crtAcos(float value) {
	if (value > -1.0f && value < 1.0f) {
		float sum = 1.0f + value;
		float difference = 1.0f - value;
		float product = sum * difference;
		float root = sqrtf(product);

		return atan2((double)root, (double)value);
	}

	return acos((double)value);
}

float Vec2::getHeading() const {
	double result = crtAcos(y);

	if (x < 0.0f)
		return kTwoPi - result;

	return result;
}

} // End of namespace Gk3

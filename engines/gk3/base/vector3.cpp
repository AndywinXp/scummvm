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

#include "common/textconsole.h"

#include "gk3/base/vector3.h"

namespace Gk3 {

static const double kApproxEqualTolerance = 0.0000009999999974752427;
static const float kWrapAnglePi = 3.1415925f;
static const double kWrapAnglePiDouble = 3.14159265359;
static const double kWrapAngleTwoPiDouble = 6.28318530718;

Vector3::Vector3(float value) {
	x = value;
	y = value;
	z = value;
}

Vector3::Vector3(float xValue, float yValue, float zValue) {
	x = xValue;
	y = yValue;
	z = zValue;
}

Vector3::Vector3(int32 xValue, int32 yValue, int32 zValue) {
	x = xValue;
	y = yValue;
	z = zValue;
}

float *Vector3::negated(float *out) const {
	float negatedX = -x;
	float negatedY = -y;
	float negatedZ = -z;

	out[0] = negatedX;
	out[1] = negatedY;
	out[2] = negatedZ;
	return out;
}

float Vector3::headingTo(const float *target) const {
	float delta[3];

	subtract(delta, target, &x);
	return atan2((double)delta[0], (double)delta[2]);
}

double Vector3::length() const {
	return sqrtf(x * x + y * y + z * z);
}

float Vector3::lengthSquared() const {
	return x * x + y * y + z * z;
}

double Vector3::distanceTo(const float *other) const {
	Vector3 delta;

	subtract(&delta.x, &x, other);
	return delta.length();
}

float Vector3::distanceSquaredTo(const float *other) const {
	Vector3 delta;

	subtract(&delta.x, &x, other);
	return delta.lengthSquared();
}

bool Vector3::approxEquals(const float *other) const {
	return fabs(x - other[0]) < kApproxEqualTolerance && fabs(y - other[1]) < kApproxEqualTolerance && fabs(z - other[2]) < kApproxEqualTolerance;
}

float *Vector3::midpointOfPair(float *out) const {
	float sum[3];
	float quotient[3];

	add(sum, &x, &this[1].x);
	divide(quotient, sum, 2.0f);
	out[0] = quotient[0];
	out[1] = quotient[1];
	out[2] = quotient[2];
	return out;
}

float *Vector3::spanOfPair(float *out) const {
	float difference[3];

	subtract(difference, &this[1].x, &x);
	out[0] = difference[0];
	out[1] = difference[1];
	out[2] = difference[2];
	return out;
}

float Vector3::getPitch() const {
	return atan2(-(double)y, (double)z);
}

float Vector3::getYaw() const {
	return atan2((double)x, (double)z);
}

void Vector3::normalize() {
	float magnitude = sqrtf(x * x + y * y + z * z);
	if (magnitude != 0.0f) {
		x = 1.0f / magnitude * x;
		y = 1.0f / magnitude * y;
		z = 1.0f / magnitude * z;
	}
}

float Vector3::yawTo(const float *target, float minDistance) const {
	float targetZ = target[2];
	float deltaZ = targetZ - z;

	if (deltaZ >= 0.0f) {
		if (deltaZ < minDistance)
			targetZ = minDistance + z;
	} else if (deltaZ > -minDistance) {
		targetZ = z - minDistance;
	}

	float deltaX = target[0] - x;
	return atan2((double)deltaX, (double)(targetZ - z));
}

float Vector3::pitchTo(const float *target, float minDistance) const {
	float targetZ = target[2];
	float deltaZ = targetZ - z;

	if (deltaZ >= 0.0f) {
		if (deltaZ < minDistance)
			targetZ = minDistance + z;
	} else if (deltaZ > -minDistance) {
		targetZ = z - minDistance;
	}

	float deltaY = target[1] - y;
	return atan2(-(double)deltaY, (double)(targetZ - z));
}

float *Vector3::add(float *out, const float *first, const float *second) {
	float sumX = first[0] + second[0];
	float sumY = first[1] + second[1];
	float sumZ = first[2] + second[2];

	out[0] = sumX;
	out[1] = sumY;
	out[2] = sumZ;
	return out;
}

float *Vector3::add(float *out, const float *vector, float value) {
	float sumX = value + vector[0];
	float sumY = value + vector[1];
	float sumZ = value + vector[2];

	out[0] = sumX;
	out[1] = sumY;
	out[2] = sumZ;
	return out;
}

float *Vector3::subtract(float *out, const float *first, const float *second) {
	float differenceX = first[0] - second[0];
	float differenceY = first[1] - second[1];
	float differenceZ = first[2] - second[2];

	out[0] = differenceX;
	out[1] = differenceY;
	out[2] = differenceZ;
	return out;
}

float *Vector3::multiply(float *out, const float *first, const float *second) {
	float productX = first[0] * second[0];
	float productY = first[1] * second[1];
	float productZ = first[2] * second[2];

	out[0] = productX;
	out[1] = productY;
	out[2] = productZ;
	return out;
}

float *Vector3::multiply(float *out, const float *vector, float value) {
	float productX = value * vector[0];
	float productY = value * vector[1];
	float productZ = value * vector[2];

	out[0] = productX;
	out[1] = productY;
	out[2] = productZ;
	return out;
}

float *Vector3::divide(float *out, const float *vector, float value) {
	if (value == 0.0f)
		warning("Vector3::divide(): division by zero");

	float quotientX = vector[0] / value;
	float quotientY = vector[1] / value;
	float quotientZ = vector[2] / value;

	out[0] = quotientX;
	out[1] = quotientY;
	out[2] = quotientZ;
	return out;
}

float *Vector3::cross(float *out, const float *first, const float *second) {
	float crossX = second[2] * first[1] - second[1] * first[2];
	float crossY = second[0] * first[2] - second[2] * first[0];
	float crossZ = second[1] * first[0] - second[0] * first[1];

	out[0] = crossX;
	out[1] = crossY;
	out[2] = crossZ;
	return out;
}

float *Vector3::normalizeAngles(float *out, float first, float second, float third) {
	float wrappedThird = wrapAngle(third);
	float wrappedSecond = wrapAngle(second);
	float wrappedFirst = wrapAngle(first);

	out[1] = wrappedSecond;
	out[0] = wrappedFirst;
	out[2] = wrappedThird;
	return out;
}

double Vector3::wrapAngle(float angle) {
	float result = angle;
	while (result >= kWrapAnglePi) {
		float reduced = result - kWrapAngleTwoPiDouble;
		if (reduced == result) {
			warning("Vector3::wrapAngle(): angle cannot be reduced");
			break;
		}

		result = reduced;
	}

	while (result <= -kWrapAnglePiDouble) {
		float raised = result + kWrapAngleTwoPiDouble;
		if (raised == result) {
			warning("Vector3::wrapAngle(): angle cannot be reduced");
			break;
		}

		result = raised;
	}

	return result;
}

} // End of namespace Gk3

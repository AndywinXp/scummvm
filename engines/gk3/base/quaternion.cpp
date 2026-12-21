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

#include "gk3/base/quaternion.h"
#include "gk3/base/vec2.h"

namespace Gk3 {

static const double kApproxEqualTolerance = 0.0000009999999974752427;
static const float kSlerpEpsilon = 0.000001f;

void Quaternion::normalize() {
	float lengthSquared = x * x + y * y + z * z + w * w;
	if (fabs(lengthSquared - 1.0f) >= kApproxEqualTolerance) {
		if (lengthSquared == 0.0f)
			warning("Quaternion::normalize(): zero length quaternion");

		float scale = sqrtf(1.0f / lengthSquared);

		x = scale * x;
		y = scale * y;
		z = scale * z;
		w = scale * w;
	}
}

float *Quaternion::toMatrix3x3(float *out) const {
	float twoX = x + x;
	float twoY = y + y;
	float twoZ = z + z;
	float xw = twoX * w;
	float yw = twoY * w;
	float zw = twoZ * w;
	float xx = twoX * x;
	float xy = twoY * x;
	float xz = twoZ * x;
	float yy = twoY * y;
	float yz = twoZ * y;
	float zz = twoZ * z;

	out[0] = 1.0f - (zz + yy);
	out[1] = xy - zw;
	out[2] = xz + yw;
	out[3] = xy + zw;
	out[4] = 1.0f - (zz + xx);
	out[5] = yz - xw;
	out[6] = xz - yw;
	out[7] = yz + xw;
	out[8] = 1.0f - (yy + xx);
	return out;
}

float *Quaternion::slerp(float t, const float *other, float *out) const {
	float dot = other[2] * z + other[1] * y + other[0] * x + w * other[3];
	float sign = 1.0f;

	if (dot < 0.0f) {
		dot = -dot;
		sign = -1.0f;
	}

	float fromScale;
	float toScale;

	if (1.0f - dot >= kSlerpEpsilon) {
		double exactTheta = Vec2::crtAcos(dot);
		float theta = exactTheta;
		float sinTheta = sin(exactTheta);

		fromScale = sin((double)((1.0f - t) * theta)) / sinTheta;
		toScale = sin((double)(theta * t)) / sinTheta;
	} else {
		fromScale = 1.0f - t;
		toScale = t;
	}

	toScale = toScale * sign;
	out[0] = toScale * other[0] + fromScale * x;
	out[1] = toScale * other[1] + fromScale * y;
	out[2] = toScale * other[2] + fromScale * z;
	out[3] = fromScale * w + toScale * other[3];
	return out;
}

} // End of namespace Gk3

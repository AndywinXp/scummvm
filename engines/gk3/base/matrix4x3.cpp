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

#include "gk3/base/matrix4x3.h"
#include "gk3/base/quaternion.h"

namespace Gk3 {

static const bool kComposeScaleMatrixFirst = true;
static const double kEulerGimbalLockEpsilon = 0.0000019073486328125;

const Matrix4x3 Matrix4x3::identity = { 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f };

void Matrix4x3::translateBy(const float *translation) {
	translateX = translation[0] + translateX;
	translateY = translation[1] + translateY;
	translateZ = translation[2] + translateZ;
}

void Matrix4x3::swapYZ() {
	float previous = m01;
	m01 = m02;
	m02 = previous;

	previous = m11;
	m11 = m12;
	m12 = previous;

	previous = m21;
	m21 = m22;
	m22 = previous;

	previous = translateY;
	translateY = translateZ;
	translateZ = previous;
}

void Matrix4x3::scale(float scaleX, float scaleY, float scaleZ) {
	m00 = scaleX * m00;
	m01 = scaleY * m01;
	m02 = scaleZ * m02;
	m10 = scaleX * m10;
	m11 = scaleY * m11;
	m12 = scaleZ * m12;
	m20 = scaleX * m20;
	m21 = scaleY * m21;
	m22 = scaleZ * m22;
	translateX = scaleX * translateX;
	translateY = scaleY * translateY;
	translateZ = scaleZ * translateZ;
}

void Matrix4x3::rotateX(float angle) {
	if (angle != 0.0f) {
		double sine = sin((double)angle);
		Matrix4x3 rotation = identity;

		rotation.m11 = cos((double)angle);
		rotation.m12 = sine;
		rotation.m21 = -sine;
		rotation.m22 = rotation.m11;
		multiply(&rotation);
	}
}

void Matrix4x3::rotateY(float angle) {
	if (angle != 0.0f) {
		double sine = sin((double)angle);
		Matrix4x3 rotation = identity;
		float cosine = cos((double)angle);

		rotation.m00 = cosine;
		rotation.m02 = -sine;
		rotation.m22 = cosine;
		rotation.m20 = sine;
		multiply(&rotation);
	}
}

void Matrix4x3::rotateZ(float angle) {
	if (angle != 0.0f) {
		double sine = sin((double)angle);
		Matrix4x3 rotation = identity;

		rotation.m00 = cos((double)angle);
		rotation.m01 = sine;
		rotation.m10 = -sine;
		rotation.m11 = rotation.m00;
		multiply(&rotation);
	}
}

const Matrix4x3 *Matrix4x3::multiply(const Matrix4x3 *other) {
	const Matrix4x3 previous = *this;

	m00 = previous.m02 * other->m20 + previous.m01 * other->m10 + previous.m00 * other->m00;
	m01 = previous.m00 * other->m01 + previous.m02 * other->m21 + previous.m01 * other->m11;
	m02 = previous.m00 * other->m02 + previous.m02 * other->m22 + previous.m01 * other->m12;
	m10 = previous.m12 * other->m20 + previous.m11 * other->m10 + previous.m10 * other->m00;
	m11 = previous.m10 * other->m01 + previous.m12 * other->m21 + previous.m11 * other->m11;
	m12 = previous.m10 * other->m02 + previous.m12 * other->m22 + previous.m11 * other->m12;
	m20 = previous.m22 * other->m20 + previous.m21 * other->m10 + previous.m20 * other->m00;
	m21 = previous.m20 * other->m01 + previous.m22 * other->m21 + previous.m21 * other->m11;
	m22 = previous.m20 * other->m02 + previous.m22 * other->m22 + previous.m21 * other->m12;
	translateX = previous.translateZ * other->m20 + previous.translateY * other->m10 + previous.translateX * other->m00 + other->translateX;
	translateY = previous.translateX * other->m01 + previous.translateZ * other->m21 + previous.translateY * other->m11 + other->translateY;
	translateZ = previous.translateX * other->m02 + previous.translateZ * other->m22 + previous.translateY * other->m12 + other->translateZ;
	return other;
}

void Matrix4x3::getEulerAngles(float *eulerX, float *eulerY, float *eulerZ) const {
	float horizontal = sqrtf(m00 * m00 + m01 * m01);
	if (horizontal <= kEulerGimbalLockEpsilon) {
		*eulerX = atan2(-(double)m21, (double)m11);
		*eulerY = atan2(-(double)m02, (double)horizontal);
		*eulerZ = 0.0f;
	} else {
		*eulerX = atan2((double)m12, (double)m22);
		*eulerY = atan2(-(double)m02, (double)horizontal);
		*eulerZ = atan2((double)m01, (double)m00);
	}
}

float *Matrix4x3::getYawPitchUnscaled(float *yaw, float *pitch) const {
	float horizontal = sqrtf(m00 * m00 + m01 * m01);

	*yaw = atan2(-(double)m21, (double)m11);
	*pitch = atan2(-(double)m02, (double)horizontal);
	return yaw;
}

void Matrix4x3::compose(const float *scaleFactors, const float *rotationQuat, const float *translation) {
	Quaternion rotation;

	rotation.x = rotationQuat[0];
	rotation.y = rotationQuat[1];
	rotation.z = rotationQuat[2];
	rotation.w = rotationQuat[3];
	rotation.toMatrix3x3(&m00);

	Matrix4x3 scaling = identity;

	scaling.m22 = scaleFactors[2];
	scaling.m00 = scaleFactors[0];
	scaling.m11 = scaleFactors[1];

	if (kComposeScaleMatrixFirst) {
		const Matrix4x3 rotated = *this;

		*this = scaling;
		multiply(&rotated);
	} else {
		multiply(&scaling);
	}

	translateX = translation[0];
	translateY = translation[1];
	translateZ = translation[2];
	swapYZ();
}

void Matrix4x3::transformPoints(float *dst, const float *src, int32 count, int32 stride) const {
	for (int32 i = 0; i < count; i++) {
		float pointX = (src[2] * m20 + src[0] * m00) + (src[1] * m10 + translateX);
		float heightPart = src[1] * m12 + translateZ;
		float depthPart = src[2] * m22 + src[0] * m02;
		float pointY = (src[2] * m21 + src[0] * m01) + (src[1] * m11 + translateY);

		dst[1] = pointY;
		dst[0] = pointX;
		dst[2] = heightPart + depthPart;
		src = (const float *)((const byte *)src + stride);
		dst += 3;
	}
}

} // End of namespace Gk3

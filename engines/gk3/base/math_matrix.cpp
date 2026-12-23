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

#include "gk3/base/chop_float.h"
#include "gk3/base/matrix3x2.h"
#include "gk3/base/matrix4x3.h"
#include "gk3/base/quaternion.h"
#include "gk3/base/vec2.h"

namespace Gk3 {

static float sumOfThreeProducts(float a, float b, float c, float d, float e, float f) {
	return chopAdd(chopAdd(chopMul(a, b), chopMul(c, d)), chopMul(e, f));
}

void Matrix3x2::scale(float scaleX, float scaleY) {
	m00 = scaleX * m00;
	m01 = scaleY * m01;
	m10 = scaleX * m10;
	m11 = scaleY * m11;
	translateX = scaleX * translateX;
	translateY = scaleY * translateY;
}

const Matrix3x2 *Matrix3x2::multiply(const Matrix3x2 *other) {
	const Matrix3x2 previous = *this;

	m00 = previous.m01 * other->m10 + previous.m00 * other->m00;
	m01 = previous.m01 * other->m11 + previous.m00 * other->m01;
	m10 = previous.m11 * other->m10 + previous.m10 * other->m00;
	m11 = previous.m11 * other->m11 + previous.m10 * other->m01;
	translateX = previous.translateY * other->m10 + previous.translateX * other->m00 + other->translateX;
	translateY = previous.translateY * other->m11 + previous.translateX * other->m01 + other->translateY;
	return other;
}

void Matrix3x2::transformPoints(float *dst, const float *src, int32 count) const {
	for (int32 i = 0; i < count; i++) {
		float pointY = src[0] * m01 + m11 * src[1] + translateY;
		float pointX = src[0] * m00 + m10 * src[1] + translateX;

		dst[0] = pointX;
		dst[1] = pointY;
		dst += 2;
		src += 2;
	}
}

static const bool kComposeScaleMatrixFirst = true;
static const double kEulerGimbalLockEpsilon = 0.0000019073486328125;

const Matrix4x3 Matrix4x3::identity = { 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f };

void Matrix4x3::translateBy(const float *translation) {
	translateX = chopAdd(translation[0], translateX);
	translateY = chopAdd(translation[1], translateY);
	translateZ = chopAdd(translation[2], translateZ);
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

		rotation.m11 = chopToFloat(cos((double)angle));
		rotation.m12 = chopToFloat(sine);
		rotation.m21 = chopToFloat(-sine);
		rotation.m22 = rotation.m11;
		multiply(&rotation);
	}
}

void Matrix4x3::rotateY(float angle) {
	if (angle != 0.0f) {
		double sine = sin((double)angle);
		Matrix4x3 rotation = identity;
		float cosine = chopToFloat(cos((double)angle));

		rotation.m00 = cosine;
		rotation.m02 = chopToFloat(-sine);
		rotation.m22 = cosine;
		rotation.m20 = chopToFloat(sine);
		multiply(&rotation);
	}
}

void Matrix4x3::rotateZ(float angle) {
	if (angle != 0.0f) {
		double sine = sin((double)angle);
		Matrix4x3 rotation = identity;

		rotation.m00 = chopToFloat(cos((double)angle));
		rotation.m01 = chopToFloat(sine);
		rotation.m10 = chopToFloat(-sine);
		rotation.m11 = rotation.m00;
		multiply(&rotation);
	}
}

const Matrix4x3 *Matrix4x3::multiply(const Matrix4x3 *other) {
	const Matrix4x3 previous = *this;

	m00 = sumOfThreeProducts(previous.m02, other->m20, previous.m01, other->m10, previous.m00, other->m00);
	m01 = sumOfThreeProducts(previous.m00, other->m01, previous.m02, other->m21, previous.m01, other->m11);
	m02 = sumOfThreeProducts(previous.m00, other->m02, previous.m02, other->m22, previous.m01, other->m12);
	m10 = sumOfThreeProducts(previous.m12, other->m20, previous.m11, other->m10, previous.m10, other->m00);
	m11 = sumOfThreeProducts(previous.m10, other->m01, previous.m12, other->m21, previous.m11, other->m11);
	m12 = sumOfThreeProducts(previous.m10, other->m02, previous.m12, other->m22, previous.m11, other->m12);
	m20 = sumOfThreeProducts(previous.m22, other->m20, previous.m21, other->m10, previous.m20, other->m00);
	m21 = sumOfThreeProducts(previous.m20, other->m01, previous.m22, other->m21, previous.m21, other->m11);
	m22 = sumOfThreeProducts(previous.m20, other->m02, previous.m22, other->m22, previous.m21, other->m12);
	translateX = chopAdd(sumOfThreeProducts(previous.translateZ, other->m20, previous.translateY, other->m10, previous.translateX, other->m00), other->translateX);
	translateY = chopAdd(sumOfThreeProducts(previous.translateX, other->m01, previous.translateZ, other->m21, previous.translateY, other->m11), other->translateY);
	translateZ = chopAdd(sumOfThreeProducts(previous.translateX, other->m02, previous.translateZ, other->m22, previous.translateY, other->m12), other->translateZ);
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

static const double kQuaternionApproxEqualTolerance = 0.0000009999999974752427;
static const float kSlerpEpsilon = 0.000001f;

void Quaternion::normalize() {
	float lengthSquared = x * x + y * y + z * z + w * w;
	if (fabs(lengthSquared - 1.0f) >= kQuaternionApproxEqualTolerance) {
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

static const double kApproxEqualTolerance = 0.0000009999999974752427;
static const double kPolarTolerance = 0.000001;
static const double kSqrtHalf = 0.7071067811865476;
static const float kSqrtHalfFloat = 0.70710677f;
static const int kNextAxis[3] = { 1, 2, 0 };

static const float kIdentity4x4[16] = {
	1.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 1.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 1.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 1.0f
};

static const Quaternion kQuatXToZ = { 0.0f, 0.70710677f, 0.0f, 0.70710677f };
static const Quaternion kQuatYToZ = { 0.70710677f, 0.0f, 0.0f, 0.70710677f };
static const Quaternion kQuat0001 = { 0.0f, 0.0f, 0.0f, 1.0f };
static const Quaternion kQuat1000 = { 1.0f, 0.0f, 0.0f, 0.0f };
static const Quaternion kQuatPPMM = { 0.5f, 0.5f, -0.5f, -0.5f };
static const Quaternion kQuatPPPP = { 0.5f, 0.5f, 0.5f, 0.5f };
static const Quaternion kQuatMPMM = { -0.5f, 0.5f, -0.5f, -0.5f };
static const Quaternion kQuatPPPM = { 0.5f, 0.5f, 0.5f, -0.5f };

float Matrix4x3::vectorDot(const float *a, const float *b) {
	return a[2] * b[2] + a[1] * b[1] + a[0] * b[0];
}

void Matrix4x3::vectorCross(const float *a, const float *b, float *cross) {
	cross[0] = b[2] * a[1] - a[2] * b[1];
	cross[1] = a[2] * b[0] - a[0] * b[2];
	cross[2] = a[0] * b[1] - b[0] * a[1];
}

void Matrix4x3::matrixMultiply(const float *a, const float *b, float *product) {
	for (int32 row = 0; row < 3; row++) {
		for (int32 col = 0; col < 3; col++)
			product[row * 4 + col] = b[8 + col] * a[row * 4 + 2] + b[col] * a[row * 4] + a[row * 4 + 1] * b[4 + col];
	}
}

void Matrix4x3::adjointTranspose(const float *matrix, float *adjointTransposed) {
	vectorCross(matrix + 4, matrix + 8, adjointTransposed);
	vectorCross(matrix + 8, matrix, adjointTransposed + 4);
	vectorCross(matrix, matrix + 4, adjointTransposed + 8);
}

Quaternion Matrix4x3::makeQuaternion(float x, float y, float z, float w) {
	Quaternion result;

	result.x = x;
	result.y = y;
	result.z = z;
	result.w = w;
	return result;
}

Quaternion Matrix4x3::quaternionConjugate(const Quaternion &quaternion) {
	Quaternion result;

	result.x = -quaternion.x;
	result.y = -quaternion.y;
	result.z = -quaternion.z;
	result.w = quaternion.w;
	return result;
}

Quaternion Matrix4x3::quaternionMultiply(const Quaternion &left, const Quaternion &right) {
	Quaternion result;

	result.w = right.w * left.w - right.x * left.x - right.y * left.y - right.z * left.z;
	result.x = right.z * left.y + left.x * right.w + right.x * left.w - left.z * right.y;
	result.y = left.z * right.x + left.y * right.w + right.y * left.w - right.z * left.x;
	result.z = left.z * right.w + right.y * left.x + right.z * left.w - left.y * right.x;
	return result;
}

Quaternion Matrix4x3::quaternionScale(const Quaternion &quaternion, float scale) {
	Quaternion result;

	result.w = quaternion.w * scale;
	result.x = quaternion.x * scale;
	result.y = quaternion.y * scale;
	result.z = quaternion.z * scale;
	return result;
}

Quaternion Matrix4x3::quaternionFromMatrix(const float *matrix) {
	Quaternion result;
	float trace = matrix[5] + matrix[10];

	if (trace + matrix[0] >= 0.0f) {
		float root = sqrtf(trace + matrix[0] + matrix[15]);
		float inverse;

		result.w = root * 0.5f;
		inverse = 0.5f / root;
		result.x = (matrix[6] - matrix[9]) * inverse;
		result.y = (matrix[8] - matrix[2]) * inverse;
		result.z = (matrix[1] - matrix[4]) * inverse;
	} else {
		int axis = 0;
		float root;
		float inverse;

		if (matrix[5] > matrix[0])
			axis = 1;

		if (matrix[10] > matrix[5 * axis])
			axis = 2;

		if (axis == 0) {
			root = sqrtf(matrix[0] - trace + matrix[15]);
			result.x = root * 0.5f;
			inverse = 0.5f / root;
			result.y = (matrix[4] + matrix[1]) * inverse;
			result.z = (matrix[8] + matrix[2]) * inverse;
			result.w = (matrix[6] - matrix[9]) * inverse;
		} else if (axis == 1) {
			root = sqrtf(matrix[5] - (matrix[0] + matrix[10]) + matrix[15]);
			result.y = root * 0.5f;
			inverse = 0.5f / root;
			result.z = (matrix[9] + matrix[6]) * inverse;
			result.x = (matrix[4] + matrix[1]) * inverse;
			result.w = (matrix[8] - matrix[2]) * inverse;
		} else {
			root = sqrtf(matrix[10] - (matrix[5] + matrix[0]) + matrix[15]);
			result.z = root * 0.5f;
			inverse = 0.5f / root;
			result.x = (matrix[8] + matrix[2]) * inverse;
			result.y = (matrix[9] + matrix[6]) * inverse;
			result.w = (matrix[1] - matrix[4]) * inverse;
		}
	}

	if (matrix[15] != 1.0f)
		result = quaternionScale(result, 1.0f / sqrtf(matrix[15]));

	return result;
}

float Matrix4x3::matrixNorm(const float *matrix, int transposed) {
	float maximum = 0.0f;

	for (int32 i = 0; i < 3; i++) {
		float sum;

		if (transposed)
			sum = fabsf(matrix[i]) + fabsf(matrix[8 + i]) + fabsf(matrix[4 + i]);
		else
			sum = fabsf(matrix[i * 4]) + fabsf(matrix[i * 4 + 2]) + fabsf(matrix[i * 4 + 1]);

		if (maximum < sum)
			maximum = sum;
	}

	return maximum;
}

float Matrix4x3::normInf(const float *matrix) {
	return matrixNorm(matrix, 0);
}

float Matrix4x3::normOne(const float *matrix) {
	return matrixNorm(matrix, 1);
}

int Matrix4x3::findMaxCol(const float *matrix) {
	float maximum = 0.0f;
	int column = -1;

	for (int32 row = 0; row < 3; row++) {
		for (int32 i = 0; i < 3; i++) {
			float value = fabsf(matrix[row * 4 + i]);

			if (value > maximum) {
				maximum = value;
				column = i;
			}
		}
	}

	return column;
}

void Matrix4x3::makeReflector(const float *v, float *u) {
	float length = sqrtf(vectorDot(v, v));

	u[0] = v[0];
	u[1] = v[1];

	if (v[2] < 0.0f)
		length = -length;

	u[2] = length + v[2];

	float scale = sqrtf(2.0f / vectorDot(u, u));

	u[0] = scale * u[0];
	u[1] = scale * u[1];
	u[2] = scale * u[2];
}

void Matrix4x3::reflectCols(float *matrix, const float *u) {
	for (int32 col = 0; col < 3; col++) {
		float dot = matrix[8 + col] * u[2] + matrix[4 + col] * u[1] + matrix[col] * u[0];

		for (int32 row = 0; row < 3; row++)
			matrix[row * 4 + col] = matrix[row * 4 + col] - dot * u[row];
	}
}

void Matrix4x3::reflectRows(float *matrix, const float *u) {
	for (int32 row = 0; row < 3; row++) {
		float dot = vectorDot(u, matrix + row * 4);

		for (int32 col = 0; col < 3; col++)
			matrix[row * 4 + col] = matrix[row * 4 + col] - dot * u[col];
	}
}

void Matrix4x3::doRank1(float *matrix, float *rotation) {
	float u[3];
	float v[3];

	for (int32 i = 0; i < 16; i++)
		rotation[i] = kIdentity4x4[i];

	int column = findMaxCol(matrix);

	if (column >= 0) {
		v[0] = matrix[column];
		v[1] = matrix[column + 4];
		v[2] = matrix[column + 8];
		makeReflector(v, v);
		reflectCols(matrix, v);

		u[0] = matrix[8];
		u[1] = matrix[9];
		u[2] = matrix[10];
		makeReflector(u, u);
		reflectRows(matrix, u);

		if (matrix[10] < 0.0f)
			rotation[10] = -1.0f;

		reflectCols(rotation, v);
		reflectRows(rotation, u);
	}
}

void Matrix4x3::doRank2(float *matrix, const float *adjointTransposed, float *rotation) {
	int column = findMaxCol(adjointTransposed);

	if (column < 0) {
		doRank1(matrix, rotation);
		return;
	}

	float v[3];
	float cross[3];

	v[0] = adjointTransposed[column];
	v[1] = adjointTransposed[column + 4];
	v[2] = adjointTransposed[column + 8];
	makeReflector(v, v);
	reflectCols(matrix, v);

	vectorCross(matrix, matrix + 4, cross);
	makeReflector(cross, cross);
	reflectRows(matrix, cross);

	float w = matrix[0];
	float z = matrix[5];
	float y = matrix[4];
	float x = matrix[1];
	float zw = z * w;
	float yx = y * x;
	float c;
	float s;
	float d;

	if (yx < zw) {
		c = z + w;
		s = y - x;
		d = sqrtf(s * s + c * c);
		rotation[4] = s / d;
		rotation[5] = c / d;
		rotation[0] = c / d;
		rotation[1] = -(s / d);
	} else {
		c = z - w;
		s = y + x;
		d = sqrtf(s * s + c * c);
		rotation[5] = c / d;
		rotation[0] = -(c / d);
		rotation[4] = s / d;
		rotation[1] = s / d;
	}

	rotation[9] = 0.0f;
	rotation[6] = 0.0f;
	rotation[8] = 0.0f;
	rotation[2] = 0.0f;
	rotation[10] = 1.0f;
	reflectCols(rotation, v);
	reflectRows(rotation, cross);
}

float Matrix4x3::polarDecomp(const float *matrix, float *rotation, float *symmetric) {
	float current[16];
	float adjointT[16];
	float previous[16];

	for (int32 i = 0; i < 3; i++) {
		for (int32 j = 0; j < 3; j++)
			current[i * 4 + j] = matrix[j * 4 + i];
	}

	float oneNorm = normOne(current);
	float infNorm = normInf(current);

	adjointTranspose(current, adjointT);

	float det = vectorDot(current, adjointT);

	for (;;) {
		// A NaN determinant compares equal to zero on the x87
		if (!(det < 0.0f || det > 0.0f)) {
			doRank2(current, adjointT, current);
			break;
		}

		float adjointOneNorm = normOne(adjointT);
		float adjointInfNorm = normInf(adjointT);
		float factor = sqrtf(sqrtf(adjointInfNorm * adjointOneNorm / (infNorm * oneNorm)) / fabsf(det));
		float factorHalf = factor * 0.5f;
		float factorInverse = 0.5f / (factor * det);

		for (int32 i = 0; i < 3; i++) {
			for (int32 j = 0; j < 3; j++)
				previous[i * 4 + j] = current[i * 4 + j];
		}

		for (int32 i = 0; i < 3; i++) {
			for (int32 j = 0; j < 3; j++)
				current[i * 4 + j] = factorInverse * adjointT[i * 4 + j] + factorHalf * current[i * 4 + j];
		}

		for (int32 i = 0; i < 3; i++) {
			for (int32 j = 0; j < 3; j++)
				previous[i * 4 + j] = previous[i * 4 + j] - current[i * 4 + j];
		}

		float differenceNorm = normOne(previous);

		oneNorm = normOne(current);
		infNorm = normInf(current);

		if (oneNorm * kPolarTolerance >= differenceNorm)
			break;

		adjointTranspose(current, adjointT);
		det = vectorDot(current, adjointT);
	}

	for (int32 i = 0; i < 3; i++) {
		for (int32 j = 0; j < 3; j++)
			rotation[i * 4 + j] = current[j * 4 + i];
	}

	rotation[11] = 0.0f;
	rotation[14] = 0.0f;
	rotation[7] = 0.0f;
	rotation[13] = 0.0f;
	rotation[3] = 0.0f;
	rotation[12] = 0.0f;
	rotation[15] = 1.0f;

	matrixMultiply(current, matrix, symmetric);

	symmetric[11] = 0.0f;
	symmetric[14] = 0.0f;
	symmetric[7] = 0.0f;
	symmetric[13] = 0.0f;
	symmetric[3] = 0.0f;
	symmetric[12] = 0.0f;
	symmetric[15] = 1.0f;

	for (int32 i = 0; i < 3; i++) {
		for (int32 j = i; j < 3; j++) {
			float average = (symmetric[i * 4 + j] + symmetric[j * 4 + i]) * 0.5f;

			symmetric[j * 4 + i] = average;
			symmetric[i * 4 + j] = average;
		}
	}

	return det;
}

void Matrix4x3::spectDecomp(float *eigenvalues, const float *symmetric, float *eigenvectors) {
	double diag[3];
	double offDiag[3];

	for (int32 i = 0; i < 16; i++)
		eigenvectors[i] = kIdentity4x4[i];

	diag[0] = symmetric[0];
	diag[1] = symmetric[5];
	diag[2] = symmetric[10];
	offDiag[0] = symmetric[6];
	offDiag[1] = symmetric[8];
	offDiag[2] = symmetric[1];

	for (int32 sweep = 20; sweep > 0; sweep--) {
		if (fabs(offDiag[2]) + fabs(offDiag[1]) + fabs(offDiag[0]) == 0.0)
			break;

		for (int i = 2; i >= 0; i--) {
			int p = kNextAxis[i];
			int q = kNextAxis[p];
			double fabsOffDiag = fabs(offDiag[i]);

			if (fabsOffDiag > 0.0) {
				double h = diag[q] - diag[p];
				double fabsH = fabs(h);
				double t;

				if (fabsOffDiag * 100.0 + fabsH == fabsH) {
					t = offDiag[i] / h;
				} else {
					double theta = h * 0.5 / offDiag[i];

					t = 1.0 / (sqrt(theta * theta + 1.0) + fabs(theta));

					if (theta < 0.0)
						t = -t;
				}

				double c = 1.0 / sqrt(t * t + 1.0);
				double s = t * c;
				double tau = s / (c + 1.0);
				double ta = t * offDiag[i];
				double offDiagQ = offDiag[q];

				offDiag[i] = 0.0;
				diag[p] = diag[p] - ta;
				diag[q] = ta + diag[q];
				offDiag[q] = offDiag[q] - (tau * offDiag[q] + offDiag[p]) * s;
				offDiag[p] = (offDiagQ - tau * offDiag[p]) * s + offDiag[p];

				for (int j = 2; j >= 0; j--) {
					double a = eigenvectors[j * 4 + p];
					double b = eigenvectors[j * 4 + q];

					eigenvectors[j * 4 + p] = a - (a * tau + b) * s;
					eigenvectors[j * 4 + q] = (a - b * tau) * s + eigenvectors[j * 4 + q];
				}
			}
		}
	}

	eigenvalues[0] = diag[0];
	eigenvalues[1] = diag[1];
	eigenvalues[2] = diag[2];
	eigenvalues[3] = 1.0f;
}

Quaternion Matrix4x3::snuggle(Quaternion quaternion, float *eigenvalues) {
	float ka[4];
	int turn = -1;
	Quaternion p;

	ka[0] = eigenvalues[0];
	ka[1] = eigenvalues[1];
	ka[2] = eigenvalues[2];

	if (ka[0] == ka[1]) {
		if (ka[0] == ka[2])
			turn = 3;
		else
			turn = 2;
	} else if (ka[0] == ka[2]) {
		turn = 1;
	} else if (ka[1] == ka[2]) {
		turn = 0;
	}

	if (turn >= 0) {
		Quaternion toZ;
		double mag[3];
		bool neg[3];
		int winner;

		if (turn == 3)
			return quaternionConjugate(quaternion);

		if (turn == 0) {
			toZ = kQuatXToZ;
			quaternion = quaternionMultiply(quaternion, toZ);
			ka[3] = ka[0];
			ka[0] = ka[2];
			ka[2] = ka[3];
		} else if (turn == 1) {
			toZ = kQuatYToZ;
			quaternion = quaternionMultiply(quaternion, toZ);
			ka[3] = ka[1];
			ka[1] = ka[2];
			ka[2] = ka[3];
		} else {
			toZ = kQuat0001;
		}

		quaternion = quaternionConjugate(quaternion);

		mag[0] = (double)quaternion.z * quaternion.z + (double)quaternion.w * quaternion.w - 0.5;
		mag[1] = (double)quaternion.x * quaternion.z - (double)quaternion.y * quaternion.w;
		mag[2] = (double)quaternion.x * quaternion.w + (double)quaternion.y * quaternion.z;

		for (int32 i = 0; i < 3; i++) {
			neg[i] = mag[i] < 0.0;

			if (neg[i])
				mag[i] = -mag[i];
		}

		if (mag[0] > mag[1]) {
			if (mag[0] > mag[2])
				winner = 0;
			else
				winner = 2;
		} else {
			if (mag[1] > mag[2])
				winner = 1;
			else
				winner = 2;
		}

		if (winner == 0) {
			if (neg[0])
				p = kQuat1000;
			else
				p = kQuat0001;
		} else if (winner == 1) {
			if (neg[1])
				p = kQuatPPMM;
			else
				p = kQuatPPPP;

			ka[3] = ka[2];
			ka[2] = ka[1];
			ka[1] = ka[0];
			ka[0] = ka[3];
		} else {
			if (neg[2])
				p = kQuatMPMM;
			else
				p = kQuatPPPM;

			ka[3] = ka[0];
			ka[0] = ka[1];
			ka[1] = ka[2];
			ka[2] = ka[3];
		}

		Quaternion qp = quaternionMultiply(quaternion, p);
		double t = sqrt(mag[winner] + 0.5);

		p = quaternionMultiply(p, makeQuaternion(0.0f, 0.0f, -qp.z / t, qp.w / t));
		p = quaternionMultiply(toZ, quaternionConjugate(p));
	} else {
		float qa[4];
		float pa[4];
		bool neg[4];
		int par = 0;
		int lo;
		int hi;
		int mode;
		double all;
		double two;
		double big;

		qa[0] = quaternion.x;
		qa[1] = quaternion.y;
		qa[2] = quaternion.z;
		qa[3] = quaternion.w;

		for (int32 i = 0; i < 4; i++) {
			pa[i] = 0.0f;
			neg[i] = qa[i] < 0.0f;

			if (neg[i])
				qa[i] = -qa[i];

			par ^= neg[i] ? 1 : 0;
		}

		if (qa[0] > qa[1])
			lo = 0;
		else
			lo = 1;

		if (qa[2] > qa[3])
			hi = 2;
		else
			hi = 3;

		if (qa[lo] > qa[hi]) {
			if (qa[lo ^ 1] > qa[hi]) {
				hi = lo;
				lo ^= 1;
			} else {
				int swapped = hi;

				hi = lo;
				lo = swapped;
			}
		} else if (qa[hi ^ 1] > qa[lo]) {
			lo = hi ^ 1;
		}

		all = ((double)qa[3] + qa[2] + qa[1] + qa[0]) * 0.5;
		two = ((double)qa[lo] + qa[hi]) * kSqrtHalf;
		big = qa[hi];

		if (all > two) {
			if (all > big)
				mode = 0;
			else
				mode = 2;
		} else {
			if (two > big)
				mode = 1;
			else
				mode = 2;
		}

		if (mode == 0) {
			for (int32 i = 0; i < 4; i++) {
				if (neg[i])
					pa[i] = -0.5f;
				else
					pa[i] = 0.5f;
			}

			if (par != 0) {
				ka[3] = ka[0];
				ka[0] = ka[1];
				ka[1] = ka[2];
				ka[2] = ka[3];
			} else {
				ka[3] = ka[2];
				ka[2] = ka[1];
				ka[1] = ka[0];
				ka[0] = ka[3];
			}
		} else if (mode == 1) {
			if (neg[hi])
				pa[hi] = -kSqrtHalfFloat;
			else
				pa[hi] = kSqrtHalfFloat;

			if (neg[lo])
				pa[lo] = -kSqrtHalfFloat;
			else
				pa[lo] = kSqrtHalfFloat;

			if (lo > hi) {
				int swapped = hi;

				hi = lo;
				lo = swapped;
			}

			if (hi == 3) {
				hi = kNextAxis[lo];
				lo = 3 - hi - lo;
			}

			ka[3] = ka[hi];
			ka[hi] = ka[lo];
			ka[lo] = ka[3];
		} else {
			if (neg[hi])
				pa[hi] = -1.0f;
			else
				pa[hi] = 1.0f;
		}

		p.x = -pa[0];
		p.y = -pa[1];
		p.z = -pa[2];
		p.w = pa[3];
	}

	eigenvalues[0] = ka[0];
	eigenvalues[1] = ka[1];
	eigenvalues[2] = ka[2];
	return p;
}

void Matrix4x3::decompAffine(const float *affine, float *parts) {
	float u[16];
	float s[16];
	float q[16];
	float kv[4];

	Quaternion translation = makeQuaternion(affine[3], affine[7], affine[11], 0.0f);

	parts[0] = translation.x;
	parts[1] = translation.y;
	parts[2] = translation.z;
	parts[3] = translation.w;

	if (polarDecomp(affine, q, s) >= 0.0f) {
		parts[16] = 1.0f;
	} else {
		for (int32 i = 0; i < 3; i++) {
			for (int32 j = 0; j < 3; j++)
				q[i * 4 + j] = -q[i * 4 + j];
		}

		parts[16] = -1.0f;
	}

	Quaternion rotation = quaternionFromMatrix(q);

	parts[4] = rotation.x;
	parts[5] = rotation.y;
	parts[6] = rotation.z;
	parts[7] = rotation.w;

	spectDecomp(kv, s, u);
	parts[12] = kv[0];
	parts[13] = kv[1];
	parts[14] = kv[2];
	parts[15] = kv[3];

	Quaternion axes = quaternionFromMatrix(u);

	parts[8] = axes.x;
	parts[9] = axes.y;
	parts[10] = axes.z;
	parts[11] = axes.w;

	Quaternion snuggled = snuggle(axes, parts + 12);
	Quaternion product = quaternionMultiply(axes, snuggled);

	parts[8] = product.x;
	parts[9] = product.y;
	parts[10] = product.z;
	parts[11] = product.w;
}

double Matrix4x3::determinant2x2(double a0, double a1, double a2, double b0, double b1, double b2) {
	return a0 * b1 - a1 * b0;
}

double Matrix4x3::determinant3x3(double a1, double a2, double a3, double a4, double a5, double a6, double a7, double a8, double a9) {
	return (a5 * a9 - a6 * a8) * a1 - (a2 * a9 - a3 * a8) * a4 + (a2 * a6 - a3 * a5) * a7;
}

double Matrix4x3::determinant(const double *m) {
	double first = determinant2x2(m[4], m[7], m[10], m[5], m[8], m[11]) * m[0];
	double second = determinant2x2(m[3], m[6], m[9], m[5], m[8], m[11]) * m[1];
	double third = determinant2x2(m[3], m[6], m[9], m[4], m[7], m[10]) * m[2];
	return third + (first - second);
}

void Matrix4x3::adjugate(double *m) {
	double o[12];

	for (int32 i = 0; i < 12; i++)
		o[i] = m[i];

	m[0] = determinant2x2(o[4], o[7], o[10], o[5], o[8], o[11]);
	m[3] = -determinant2x2(o[3], o[6], o[9], o[5], o[8], o[11]);
	m[6] = determinant2x2(o[3], o[6], o[9], o[4], o[7], o[10]);
	m[9] = -determinant3x3(o[3], o[6], o[9], o[4], o[7], o[10], o[5], o[8], o[11]);
	m[1] = -determinant2x2(o[1], o[7], o[10], o[2], o[8], o[11]);
	m[4] = determinant2x2(o[0], o[6], o[9], o[2], o[8], o[11]);
	m[7] = -determinant2x2(o[0], o[6], o[9], o[1], o[7], o[10]);
	m[10] = determinant3x3(o[0], o[6], o[9], o[1], o[7], o[10], o[2], o[8], o[11]);
	m[2] = determinant2x2(o[1], o[4], o[10], o[2], o[5], o[11]);
	m[5] = -determinant2x2(o[0], o[3], o[9], o[2], o[5], o[11]);
	m[8] = determinant2x2(o[0], o[3], o[9], o[1], o[4], o[10]);
	m[11] = -determinant3x3(o[0], o[3], o[9], o[1], o[4], o[10], o[2], o[5], o[11]);
}

float *Matrix4x3::decompose(float *scaleFactors, float *rotationQuat, float *translation) const {
	Matrix4x3 swapped = *this;
	float affine[16];
	float parts[17];

	swapped.swapYZ();

	affine[0] = swapped.m00;
	affine[1] = swapped.m10;
	affine[2] = swapped.m20;
	affine[3] = swapped.translateX;
	affine[4] = swapped.m01;
	affine[5] = swapped.m11;
	affine[6] = swapped.m21;
	affine[7] = swapped.translateY;
	affine[8] = swapped.m02;
	affine[9] = swapped.m12;
	affine[10] = swapped.m22;
	affine[11] = swapped.translateZ;
	affine[12] = 0.0f;
	affine[13] = 0.0f;
	affine[14] = 0.0f;
	affine[15] = 1.0f;

	decompAffine(affine, parts);

	scaleFactors[0] = parts[12];
	scaleFactors[1] = parts[13];
	scaleFactors[2] = parts[14];
	rotationQuat[0] = parts[4];
	rotationQuat[1] = parts[5];
	rotationQuat[2] = parts[6];
	rotationQuat[3] = parts[7];
	translation[0] = parts[0];
	translation[1] = parts[1];
	translation[2] = parts[2];
	return translation;
}

void Matrix4x3::getYawPitch(float *yaw, float *pitch) const {
	float scaleFactors[3];
	float rotationQuat[4];
	float translation[3];

	decompose(scaleFactors, rotationQuat, translation);

	if (fabs(scaleFactors[0] - 1.0f) >= kApproxEqualTolerance || fabs(scaleFactors[1] - 1.0f) >= kApproxEqualTolerance || fabs(scaleFactors[2] - 1.0f) >= kApproxEqualTolerance) {
		Matrix4x3 unscaled = *this;

		if (scaleFactors[0] == 0.0f || scaleFactors[1] == 0.0f || scaleFactors[2] == 0.0f)
			warning("Matrix4x3::getYawPitch(): division by zero");

		unscaled.scale(1.0f / scaleFactors[0], 1.0f / scaleFactors[1], 1.0f / scaleFactors[2]);
		unscaled.getYawPitchUnscaled(yaw, pitch);
	} else {
		getYawPitchUnscaled(yaw, pitch);
	}
}

void Matrix4x3::invert() {
	double m[12];

	m[0] = m00;
	m[1] = m01;
	m[2] = m02;
	m[3] = m10;
	m[4] = m11;
	m[5] = m12;
	m[6] = m20;
	m[7] = m21;
	m[8] = m22;
	m[9] = translateX;
	m[10] = translateY;
	m[11] = translateZ;

	double det = determinant(m);

	if (det == 0.0)
		warning("Matrix4x3::invert(): zero determinant");

	adjugate(m);

	m00 = m[0] / det;
	m01 = m[1] / det;
	m02 = m[2] / det;
	m10 = m[3] / det;
	m11 = m[4] / det;
	m12 = m[5] / det;
	m20 = m[6] / det;
	m21 = m[7] / det;
	m22 = m[8] / det;
	translateX = m[9] / det;
	translateY = m[10] / det;
	translateZ = m[11] / det;
}

} // End of namespace Gk3

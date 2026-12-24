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

#ifndef GK3_BASE_MATH_TYPES_H
#define GK3_BASE_MATH_TYPES_H

#include "common/array.h"
#include "common/scummsys.h"

namespace Gk3 {

class Quaternion;

class Matrix3x2 {
public:
	void scale(float scaleX, float scaleY);
	const Matrix3x2 *multiply(const Matrix3x2 *other);
	void transformPoints(float *dst, const float *src, int32 count) const;

	float m00 = 0.0f;
	float m01 = 0.0f;
	float m10 = 0.0f;
	float m11 = 0.0f;
	float translateX = 0.0f;
	float translateY = 0.0f;
};

class Matrix4x3 {
public:
	void translateBy(const float *translation);
	void swapYZ();
	void scale(float scaleX, float scaleY, float scaleZ);
	void rotateX(float angle);
	void rotateY(float angle);
	void rotateZ(float angle);
	const Matrix4x3 *multiply(const Matrix4x3 *other);
	void getEulerAngles(float *eulerX, float *eulerY, float *eulerZ) const;
	float *getYawPitchUnscaled(float *yaw, float *pitch) const;
	void compose(const float *scaleFactors, const float *rotationQuat, const float *translation);
	void transformPoints(float *dst, const float *src, int32 count, int32 stride) const;

	float *decompose(float *scaleFactors, float *rotationQuat, float *translation) const;
	void getYawPitch(float *yaw, float *pitch) const;
	void invert();

	float m00;
	float m01;
	float m02;
	float m10;
	float m11;
	float m12;
	float m20;
	float m21;
	float m22;
	float translateX;
	float translateY;
	float translateZ;

	static const Matrix4x3 identity;

private:
	static float vectorDot(const float *a, const float *b);
	static void vectorCross(const float *a, const float *b, float *cross);
	static void matrixMultiply(const float *a, const float *b, float *product);
	static void adjointTranspose(const float *matrix, float *adjointTransposed);
	static Quaternion makeQuaternion(float x, float y, float z, float w);
	static Quaternion quaternionConjugate(const Quaternion &quaternion);
	static Quaternion quaternionMultiply(const Quaternion &left, const Quaternion &right);
	static Quaternion quaternionScale(const Quaternion &quaternion, float scale);
	static Quaternion quaternionFromMatrix(const float *matrix);
	static float matrixNorm(const float *matrix, int transposed);
	static float normInf(const float *matrix);
	static float normOne(const float *matrix);
	static int findMaxCol(const float *matrix);
	static void makeReflector(const float *v, float *u);
	static void reflectCols(float *matrix, const float *u);
	static void reflectRows(float *matrix, const float *u);
	static void doRank1(float *matrix, float *rotation);
	static void doRank2(float *matrix, const float *adjointTransposed, float *rotation);
	static float polarDecomp(const float *matrix, float *rotation, float *symmetric);
	static void spectDecomp(float *eigenvalues, const float *symmetric, float *eigenvectors);
	static Quaternion snuggle(Quaternion quaternion, float *eigenvalues);
	static void decompAffine(const float *affine, float *parts);
	static double determinant2x2(double a0, double a1, double a2, double b0, double b1, double b2);
	static double determinant3x3(double a1, double a2, double a3, double a4, double a5, double a6, double a7, double a8, double a9);
	static double determinant(const double *m);
	static void adjugate(double *m);
};

class Quaternion {
public:
	void normalize();
	float *toMatrix3x3(float *out) const;
	float *slerp(float t, const float *other, float *out) const;

	float x;
	float y;
	float z;
	float w;
};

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

class Vec3 {
public:
	static Vec3 minimum(const Vec3 &first, const Vec3 &second);
	static Vec3 maximum(const Vec3 &first, const Vec3 &second);

	float x;
	float y;
	float z;

	static const Vec3 zero;
	static const Vec3 one;
	static const Vec3 huge;
};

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

	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
};

} // End of namespace Gk3

#endif // GK3_BASE_MATH_TYPES_H

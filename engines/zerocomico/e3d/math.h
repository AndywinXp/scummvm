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

#ifndef ZEROCOMICO_E3D_MATH_H
#define ZEROCOMICO_E3D_MATH_H

#include "common/scummsys.h"

namespace ZeroComico {
namespace E3d {

class E3dApi;
class Matrix3;

class Vec3 {
public:
	float _x = 0.0f;
	float _y = 0.0f;
	float _z = 0.0f;

	float *set(float newX, float newY, float newZ);
	char *toString(char *buffer);
	Vec3 *add(Vec3 *out, Vec3 *other);
	Vec3 *sub(Vec3 *out, Vec3 *other);
	Vec3 *addAssign(Vec3 *other);
	Vec3 *subAssign(Vec3 *other);
	Vec3 *mulMat3(Matrix3 *matrix);
	Vec3 *mulMat3To(Vec3 *out, Matrix3 *matrix);
	Vec3 *mulMat3TransposedTo(Vec3 *out, Matrix3 *matrix);
	Vec3 *cross(Vec3 *out, Vec3 *other);
	Vec3 *scale(Vec3 *out, float factor);
	Vec3 *min(Vec3 *out, Vec3 *other);
	Vec3 *max(Vec3 *out, Vec3 *other);
	Vec3 *minAssign(Vec3 *other);
	Vec3 *maxAssign(Vec3 *other);
	double dot(Vec3 *other);
	double distance(Vec3 *other);
	int isEqual(Vec3 *other);
	Vec3 *normalizeTo(Vec3 *out);
	Vec3 *negateTo(Vec3 *out);
	Matrix3 *mulMat3Swapped(Matrix3 *matrix, Vec3 *out);
	void mulMat3TransposedSwapped(Matrix3 *matrix, Vec3 *out);
};

class Matrix3 {
public:
	float _m[9] = {};

	void normalizeRows(float *destination);
	void normalizeRowsTo(float *destination);
	void scaleColumns(float *scales);
	float *scaleDiagonal(float *scales);
	float *multiply(float *left, float *right);
	float *multiplyInPlace(float *other);
	float *product(float *destination, float *other);
	float *add(float *destination, float *other);
	void addInPlace(float *other);
	float *subtract(float *destination, float *other);
	void subtractInPlace(float *other);
	void *transpose(void *destination);
	float *negate(float *destination);
	int setIdentity();
	int setZero();
	void fromEuler(float angleA, float angleB, float angleC);
	void fromAxisAngle(float axisX, float axisY, float axisZ, float angle);
};

class Vector4 {
public:
	float _x = 0.0f;
	float _y = 0.0f;
	float _z = 0.0f;
	float _w = 0.0f;

	float *scale(float *out, float factor);
	void clamp(float low, float high);
};

class Quaternion {
public:
	float _x = 0.0f;
	float _y = 0.0f;
	float _z = 0.0f;
	float _w = 0.0f;

	char *toString(char *buffer);
	float *setAxisAngle(float *axis, float angle);
	double length();
	void scale(float factor);
	void normalize();
	void assignSum(float *left, float *right);
	void assignDifference(float *left, float *right);
	void addAssign(float *other);
	void subtractAssign(float *other);
	int multiply(float *left, float *right);
	int divide(float *dividend, float *divisor);
	void squareAssign();
	void applyHalfAngleMapping();
	double cosAngle(float *other);
	double dot(float *other);
	void setLength(float newLength);
	int equals(float *other);
	void invert();
	int conjugateNormalized();
	void exp();
	void log();
	void logDifference(float *from, float *to);
	void slerp(float *from, float *to, float spinTurns, float amount);
	float *toMatrix(float *matrix);
};

class Color3 {
public:
	float _r = 0.0f;
	float _g = 0.0f;
	float _b = 0.0f;

	void clamp(float low, float high);
	Vec3 *scale(Vec3 *out, float factor);
};

class Color4 {
public:
	float _r = 0.0f;
	float _g = 0.0f;
	float _b = 0.0f;
	float _a = 0.0f;

	int set(int red, int green, int blue, int alpha);
	int reset();
};

class Cpu {
public:
	static int getTransformVariant();
};

typedef void (*VertexTransformFn)(E3dApi *api, float *matrix, float *translation, int32 count, float *source, void *output);

struct ProjectedVertex {
	int32 outcode = 0;
	float x = 0.0f;
	float y = 0.0f;
	float w = 0.0f;
};

class VertexTransform {
public:
	VertexTransformFn _projectVerticesFn;
	VertexTransformFn _projectVerticesClippedFn;
	VertexTransformFn _transformVerticesFn;

	VertexTransform();

	int selectVariant();

	static void projectVerticesScalar(E3dApi *api, float *matrix, float *translation, int32 count, float *source, void *output);
	static void transformVerticesScalar(E3dApi *api, float *matrix, float *translation, int32 count, float *source, void *output);
	static void projectVerticesClippedScalar(E3dApi *api, float *matrix, float *translation, int32 count, float *source, void *output);
	static void projectVertices(E3dApi *api, float *matrix, float *translation, int32 count, float *source, void *output);
	static void projectVerticesClipped(E3dApi *api, float *matrix, float *translation, int32 count, float *source, void *output);
};

class AnimationTrack {
public:
	static float *computeTcbFactors(float *previous, float *current, float *next, float *out);
};

// Same generator as rand() of the original's C runtime: the fixed seeds give the original's sequences
class CrtRandom {
public:
	CrtRandom() : _state(1) {
	}

	void seed(uint32 value) {
		_state = value;
	}

	int next() {
		_state = _state * 214013 + 2531011;

		return (int)((_state >> 16) & 0x7FFF);
	}

	double nextScaled(double factor) {
		return (double)(float)((double)next() * factor);
	}

private:
	uint32 _state;
};

int64 ceilToInt64(float value);
int32 roundDownToMultiple(float value, int32 multiple);
int32 getLowestBitIndex(int32 value);
float *makeMatrix4x4(float *rotation, float *translation, float *out);
double lengthSquared(float *vector);
double dot3(float *first, float *second);
float *makeIdentity4x4(float *out);
int32 makeLookAtMatrix(float *out, float *eye, float *target, float *up);
int32 makeProjectionMatrix(float *out, float fieldOfView, float aspect, float nearPlane, float farPlane);
void makeRotationX(float *out, float angle);
void makeRotationY(float *out, float angle);
void makeRotationZ(float *out, float angle);
double accumulateBoneVertices(int32 mode, float *matrix, float *translation, int32 count, const void *weights, float *source, float *destination);
void projectVerticesFromTriples(E3dApi *api, float *scale, int32 count, float *source, void *output);
void projectVerticesFromQuads(E3dApi *api, float *scale, int32 count, float *source, void *output);

} // End of namespace E3d
} // End of namespace ZeroComico

#endif

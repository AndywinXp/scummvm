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

#include "common/endian.h"
#include "common/scummsys.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "zerocomico/e3d/api.h"
#include "zerocomico/e3d/math.h"

namespace ZeroComico {
namespace E3d {

static const int32 kInvalidArgument = (int32)0x80070057;
static const int32 kToStringCapacity = 64;

static int32 floatBits(float value) {
	int32 bits;

	memcpy(&bits, &value, sizeof(bits));
	return bits;
}

VertexTransform::VertexTransform() {
	_projectVerticesFn = nullptr;
	_projectVerticesClippedFn = nullptr;
	_transformVerticesFn = nullptr;
}

int VertexTransform::selectVariant() {
	_projectVerticesFn = projectVerticesScalar;
	_projectVerticesClippedFn = projectVerticesClippedScalar;
	_transformVerticesFn = transformVerticesScalar;

	int variant = Cpu::getTransformVariant();

	if (variant == 1 || (variant > 2 && variant <= 4)) {
		_projectVerticesFn = projectVertices;
		_projectVerticesClippedFn = projectVerticesClipped;
		_transformVerticesFn = transformVerticesScalar;
	}

	return 10;
}

float *Vector4::scale(float *out, float factor) {
	float result[4];

	result[0] = factor * _x;
	result[1] = factor * _y;
	result[2] = factor * _z;
	result[3] = factor * _w;
	memcpy(out, result, sizeof(result));
	return out;
}

void VertexTransform::projectVerticesScalar(E3dApi *api, float *matrix, float *translation, int32 count, float *source, void *output) {
	ProjectedVertex *out = (ProjectedVertex *)output;
	Matrix3 *rotation = (Matrix3 *)matrix;
	Vec3 *offset = (Vec3 *)translation;
	Vec3 *vertex = (Vec3 *)source;

	while (count > 0) {
		Vec3 rotated;
		Vec3 moved;

		out->outcode = 0;

		Vec3 *sum = vertex->mulMat3To(&rotated, rotation)->add(&moved, offset);
		float inverse = 1.0f / sum->_z;
		float px = sum->_x;
		float py = sum->_y;

		vertex++;
		count--;
		out->w = inverse;
		out->x = inverse * px + api->_viewport.centerX;
		out->y = inverse * py + api->_viewport.centerY;
		out++;
	}
}

void VertexTransform::transformVerticesScalar(E3dApi *api, float *matrix, float *translation, int32 count, float *source, void *output) {
	ProjectedVertex *out = (ProjectedVertex *)output;
	Matrix3 *rotation = (Matrix3 *)matrix;
	Vec3 *offset = (Vec3 *)translation;
	Vec3 *vertex = (Vec3 *)source;

	while (count > 0) {
		Vec3 rotated;
		Vec3 moved;

		out->outcode = 0;

		Vec3 *sum = vertex->mulMat3To(&rotated, rotation)->add(&moved, offset);

		out->x = sum->_x;
		out->y = sum->_y;
		out->w = sum->_z;
		out++;
		vertex++;
		count--;
	}
}

void VertexTransform::projectVerticesClippedScalar(E3dApi *api, float *matrix, float *translation, int32 count, float *source, void *output) {
	ProjectedVertex *out = (ProjectedVertex *)output;
	Matrix3 *rotation = (Matrix3 *)matrix;
	Vec3 *offset = (Vec3 *)translation;
	Vec3 *vertex = (Vec3 *)source;

	while (count > 0) {
		Vec3 rotated;
		Vec3 moved;
		Vec3 *sum = vertex->mulMat3To(&rotated, rotation)->add(&moved, offset);
		Vec3 point = *sum;

		if (point._z > api->_currentClipFront) {
			float inverse = 1.0f / point._z;

			out->w = inverse;

			float px = inverse * point._x + api->_viewport.centerX;

			out->x = px;

			float py = inverse * point._y + api->_viewport.centerY;

			out->outcode = 0;
			out->y = py;

			if (px < api->_viewport.x0)
				out->outcode |= 1;

			if (px > api->_viewport.x1)
				out->outcode |= 2;

			if (py < api->_viewport.y0)
				out->outcode |= 4;

			if (py > api->_viewport.y1)
				out->outcode |= 8;
		} else {
			out->outcode = 16;
			out->x = point._x;
			out->y = point._y;
			out->w = point._z;
		}

		out++;
		vertex++;
		count--;
	}
}

void Matrix3::normalizeRows(float *destination) {
	Vec3 normalized;
	Vec3 *row = (Vec3 *)destination;

	*row = *((Vec3 *)&_m[0])->normalizeTo(&normalized);
	*(row + 1) = *((Vec3 *)&_m[3])->normalizeTo(&normalized);
	*(row + 2) = *((Vec3 *)&_m[6])->normalizeTo(&normalized);
}

void Matrix3::normalizeRowsTo(float *destination) {
	Vec3 normalized;
	float result[9];
	Vec3 *row;

	row = ((Vec3 *)&_m[0])->normalizeTo(&normalized);
	result[0] = row->_x;
	result[1] = row->_y;
	result[2] = row->_z;
	row = ((Vec3 *)&_m[3])->normalizeTo(&normalized);
	result[3] = row->_x;
	result[4] = row->_y;
	result[5] = row->_z;
	row = ((Vec3 *)&_m[6])->normalizeTo(&normalized);
	result[6] = row->_x;
	result[7] = row->_y;
	result[8] = row->_z;
	memcpy(destination, result, sizeof(result));
}

void Matrix3::scaleColumns(float *scales) {
	_m[0] = scales[0] * _m[0];
	_m[1] = _m[1] * scales[1];
	_m[2] = _m[2] * scales[2];
	_m[3] = _m[3] * scales[0];
	_m[4] = _m[4] * scales[1];
	_m[5] = _m[5] * scales[2];
	_m[6] = _m[6] * scales[0];
	_m[7] = _m[7] * scales[1];
	_m[8] = _m[8] * scales[2];
}

float *Matrix3::scaleDiagonal(float *scales) {
	_m[0] = scales[0] * _m[0];
	_m[4] = scales[1] * _m[4];
	_m[8] = scales[2] * _m[8];
	return scales;
}

float *Matrix3::multiply(float *left, float *right) {
	float result[9];

	result[0] = left[0] * right[0] + left[1] * right[3] + right[6] * left[2];
	result[1] = right[7] * left[2] + left[0] * right[1] + left[1] * right[4];
	result[2] = left[0] * right[2] + left[1] * right[5] + right[8] * left[2];
	result[3] = left[5] * right[6] + left[4] * right[3] + left[3] * right[0];
	result[4] = left[3] * right[1] + right[7] * left[5] + right[4] * left[4];
	result[5] = left[5] * right[8] + left[4] * right[5] + left[3] * right[2];
	result[6] = left[7] * right[3] + left[6] * right[0] + left[8] * right[6];
	result[7] = right[7] * left[8] + right[4] * left[7] + left[6] * right[1];
	result[8] = left[8] * right[8] + left[7] * right[5] + left[6] * right[2];
	memcpy(_m, result, sizeof(result));
	return left;
}

float *Matrix3::multiplyInPlace(float *other) {
	float result[9];

	result[0] = other[3] * _m[1] + other[0] * _m[0] + _m[2] * other[6];
	result[1] = other[4] * _m[1] + other[7] * _m[2] + other[1] * _m[0];
	result[2] = other[8] * _m[2] + other[2] * _m[0] + other[5] * _m[1];
	result[3] = other[3] * _m[4] + _m[3] * other[0] + other[6] * _m[5];
	result[4] = other[7] * _m[5] + other[4] * _m[4] + other[1] * _m[3];
	result[5] = other[8] * _m[5] + other[5] * _m[4] + other[2] * _m[3];
	result[6] = _m[8] * other[6] + _m[7] * other[3] + other[0] * _m[6];
	result[7] = _m[8] * other[7] + _m[7] * other[4] + other[1] * _m[6];
	result[8] = other[2] * _m[6] + _m[8] * other[8] + _m[7] * other[5];
	memcpy(_m, result, sizeof(result));
	return _m;
}

float *Matrix3::product(float *destination, float *other) {
	float result[9];

	result[0] = other[3] * _m[1] + other[0] * _m[0] + _m[2] * other[6];
	result[1] = other[4] * _m[1] + other[7] * _m[2] + other[1] * _m[0];
	result[2] = other[8] * _m[2] + other[2] * _m[0] + other[5] * _m[1];
	result[3] = other[3] * _m[4] + _m[3] * other[0] + other[6] * _m[5];
	result[4] = other[7] * _m[5] + other[4] * _m[4] + other[1] * _m[3];
	result[5] = other[8] * _m[5] + other[5] * _m[4] + other[2] * _m[3];
	result[6] = _m[8] * other[6] + _m[7] * other[3] + other[0] * _m[6];
	result[7] = _m[8] * other[7] + _m[7] * other[4] + other[1] * _m[6];
	result[8] = other[2] * _m[6] + _m[8] * other[8] + _m[7] * other[5];
	memcpy(destination, result, sizeof(result));
	return destination;
}

float *Matrix3::add(float *destination, float *other) {
	float result[9];

	result[0] = other[0] + _m[0];
	result[1] = other[1] + _m[1];
	result[2] = other[2] + _m[2];
	result[3] = other[3] + _m[3];
	result[4] = other[4] + _m[4];
	result[5] = other[5] + _m[5];
	result[6] = other[6] + _m[6];
	result[7] = other[7] + _m[7];
	result[8] = other[8] + _m[8];
	memcpy(destination, result, sizeof(result));
	return destination;
}

void Matrix3::addInPlace(float *other) {
	_m[0] = other[0] + _m[0];
	_m[1] = other[1] + _m[1];
	_m[2] = other[2] + _m[2];
	_m[3] = other[3] + _m[3];
	_m[4] = other[4] + _m[4];
	_m[5] = other[5] + _m[5];
	_m[6] = other[6] + _m[6];
	_m[7] = other[7] + _m[7];
	_m[8] = other[8] + _m[8];
}

float *Matrix3::subtract(float *destination, float *other) {
	float result[9];

	result[0] = _m[0] - other[0];
	result[1] = _m[1] - other[1];
	result[2] = _m[2] - other[2];
	result[3] = _m[3] - other[3];
	result[4] = _m[4] - other[4];
	result[5] = _m[5] - other[5];
	result[6] = _m[6] - other[6];
	result[7] = _m[7] - other[7];
	result[8] = _m[8] - other[8];
	memcpy(destination, result, sizeof(result));
	return destination;
}

void Matrix3::subtractInPlace(float *other) {
	_m[0] = _m[0] - other[0];
	_m[1] = _m[1] - other[1];
	_m[2] = _m[2] - other[2];
	_m[3] = _m[3] - other[3];
	_m[4] = _m[4] - other[4];
	_m[5] = _m[5] - other[5];
	_m[6] = _m[6] - other[6];
	_m[7] = _m[7] - other[7];
	_m[8] = _m[8] - other[8];
}

void *Matrix3::transpose(void *destination) {
	float result[9];

	result[0] = _m[0];
	result[1] = _m[3];
	result[2] = _m[6];
	result[3] = _m[1];
	result[4] = _m[4];
	result[5] = _m[7];
	result[6] = _m[2];
	result[7] = _m[5];
	result[8] = _m[8];
	memcpy(destination, result, sizeof(result));
	return destination;
}

float *Matrix3::negate(float *destination) {
	float result[9];

	result[0] = -_m[0];
	result[1] = -_m[1];
	result[2] = -_m[2];
	result[3] = -_m[3];
	result[4] = -_m[4];
	result[5] = -_m[5];
	result[6] = -_m[6];
	result[7] = -_m[7];
	result[8] = -_m[8];
	memcpy(destination, result, sizeof(result));
	return destination;
}

int Matrix3::setIdentity() {
	_m[0] = 1.0f;
	_m[1] = 0.0f;
	_m[2] = 0.0f;
	_m[3] = 0.0f;
	_m[4] = 1.0f;
	_m[5] = 0.0f;
	_m[6] = 0.0f;
	_m[7] = 0.0f;
	_m[8] = 1.0f;
	return 0;
}

int Matrix3::setZero() {
	_m[0] = 0.0f;
	_m[1] = 0.0f;
	_m[2] = 0.0f;
	_m[3] = 0.0f;
	_m[4] = 0.0f;
	_m[5] = 0.0f;
	_m[6] = 0.0f;
	_m[7] = 0.0f;
	_m[8] = 0.0f;
	return 0;
}

void Matrix3::fromEuler(float angleA, float angleB, float angleC) {
	double sinA = sin((double)angleA);
	float cosA = (float)cos((double)angleA);
	double sinB = sin((double)angleB);
	float cosB = (float)cos((double)angleB);
	double sinC = sin((double)angleC);
	float cosC = (float)cos((double)angleC);
	float sinCsinB = (float)(sinC * sinB);
	float sinCcosB = (float)(sinC * cosB);
	float cosCcosB = cosC * cosB;
	float sinCsinBsinA = (float)((double)sinCsinB * sinA);
	float sinBsinA = (float)(sinB * sinA);
	float sinBsinAcosC = sinBsinA * cosC;
	float sinCcosBsinA = (float)((double)sinCcosB * sinA);
	float cosCsinB = (float)((double)cosC * sinB);
	float cosCcosBsinA = (float)((double)cosCcosB * sinA);

	_m[0] = sinCsinBsinA + cosCcosB;
	_m[1] = sinBsinAcosC - sinCcosB;
	_m[2] = (float)(sinB * cosA);
	_m[3] = (float)(sinC * cosA);
	_m[4] = cosC * cosA;
	_m[5] = (float)-sinA;
	_m[6] = sinCcosBsinA - cosCsinB;
	_m[7] = cosCcosBsinA + sinCsinB;
	_m[8] = cosB * cosA;
}

void Matrix3::fromAxisAngle(float axisX, float axisY, float axisZ, float angle) {
	double sine = sin((double)angle);
	float cosine = (float)cos((double)angle);
	float xx = axisX * axisX;
	float yy = axisY * axisY;
	float zz = axisZ * axisZ;
	float oneMinusCos = 1.0f - cosine;
	float xScaled = oneMinusCos * axisX;
	float xy = xScaled * axisY;
	float yz = oneMinusCos * axisY * axisZ;
	float xz = xScaled * axisZ;
	float sx = (float)(sine * axisX);
	float sy = (float)(sine * axisY);
	float sz = (float)(sine * axisZ);

	_m[0] = xx + cosine - xx * cosine;
	_m[1] = sz + xy;
	_m[2] = xz - sy;
	_m[3] = xy - sz;
	_m[4] = yy + cosine - yy * cosine;
	_m[5] = sx + yz;
	_m[6] = sy + xz;
	_m[7] = yz - sx;
	_m[8] = zz + cosine - zz * cosine;
}

double accumulateBoneVertices(int32 mode, float *matrix, float *translation, int32 count, const void *weights, float *source, float *destination) {
	const byte *record = (const byte *)weights;
	Matrix3 *rotation = (Matrix3 *)matrix;
	Vec3 *offset = (Vec3 *)translation;
	Vec3 *vertex = (Vec3 *)source;

	if (count <= 0)
		return (double)-1.0e37f;

	do {
		Vec3 rotated;
		Vec3 moved;
		Vec3 *sum = vertex->mulMat3To(&rotated, rotation)->add(&moved, offset);
		float weight = *(const float *)(record + 4);
		float px = sum->_x;
		float py = sum->_y;
		float pz = sum->_z;
		uint32 index = READ_LE_UINT16(record);
		float *target = destination + 3 * index;

		record += 8;
		vertex++;
		target[0] = px * weight + target[0];
		target[1] = py * weight + target[1];
		target[2] = pz * weight + target[2];
		count--;
	} while (count != 0);

	return (double)-1.0e37f;
}

void projectVerticesFromTriples(E3dApi *api, float *scale, int32 count, float *source, void *output) {
	ProjectedVertex *out = (ProjectedVertex *)output;

	while (count > 0) {
		if (source[2] > 0.0f) {
			float inverse = 1.0f / (scale[2] * source[2]);

			out->w = inverse;

			float px = inverse * scale[0] * source[0] + api->_viewport.centerX;

			out->x = px;

			float py = scale[1] * source[1] * out->w + api->_viewport.centerY;

			out->outcode = 0;
			out->y = py;

			if (px < api->_viewport.x0)
				out->outcode |= 1;

			if (px > api->_viewport.x1)
				out->outcode |= 2;

			if (py < api->_viewport.y0)
				out->outcode |= 4;

			if (py > api->_viewport.y1)
				out->outcode |= 8;
		} else {
			out->outcode = 16;
			out->w = scale[2] * source[2];
			out->x = scale[0] * source[0];
			out->y = scale[1] * source[1];
		}

		out++;
		source += 3;
		count--;
	}
}

void projectVerticesFromQuads(E3dApi *api, float *scale, int32 count, float *source, void *output) {
	ProjectedVertex *out = (ProjectedVertex *)output;
	float *point = source + 3;

	while (count > 0) {
		if (*point > 0.0f) {
			float inverse = 1.0f / (scale[2] * *point);

			out->w = inverse;

			float px = inverse * (*(point - 2) * scale[0]) + api->_viewport.centerX;

			out->x = px;

			float py = *(point - 1) * scale[1] * out->w + api->_viewport.centerY;

			out->outcode = 0;
			out->y = py;

			if (px < api->_viewport.x0)
				out->outcode |= 1;

			if (px > api->_viewport.x1)
				out->outcode |= 2;

			if (py < api->_viewport.y0)
				out->outcode |= 4;

			if (py > api->_viewport.y1)
				out->outcode |= 8;
		} else {
			out->outcode = 16;
			out->w = scale[2] * *point;
			out->x = *(point - 2) * scale[0];
			out->y = *(point - 1) * scale[1];
		}

		out++;
		point += 4;
		count--;
	}
}

int64 ceilToInt64(float value) {
	return (int64)ceil((double)value);
}

int32 roundDownToMultiple(float value, int32 multiple) {
	if (multiple == 0) {
		warning("roundDownToMultiple(): division by zero");
		return 0;
	}

	return (int32)(multiple * (int64)(value / (float)multiple));
}

int Color4::set(int red, int green, int blue, int alpha) {
	memcpy(&_r, &red, sizeof(_r));
	memcpy(&_g, &green, sizeof(_g));
	memcpy(&_b, &blue, sizeof(_b));
	memcpy(&_a, &alpha, sizeof(_a));
	return blue;
}

int Color4::reset() {
	_b = 0.0f;
	_g = 0.0f;
	_r = 0.0f;
	_a = 1.0f;
	return 0;
}

void Color3::clamp(float low, float high) {
	float value;

	if (_r >= low)
		value = _r;
	else
		value = low;

	_r = value;

	if (value > high)
		value = high;

	_r = value;

	if (_g >= low)
		value = _g;
	else
		value = low;

	_g = value;

	if (value > high)
		value = high;

	_g = value;

	if (_b >= low)
		value = _b;
	else
		value = low;

	_b = value;

	if (value > high)
		value = high;

	_b = value;
}

Vec3 *Color3::scale(Vec3 *out, float factor) {
	return reinterpret_cast<Vec3 *>(this)->scale(out, factor);
}

char *Vec3::toString(char *buffer) {
	if (buffer == nullptr) {
		warning("Vec3::toString(): no destination buffer");
		return nullptr;
	}

	snprintf(buffer, kToStringCapacity, "V:(%.2f,%.2f,%.2f)", (double)_x, (double)_y, (double)_z);
	return buffer;
}

Vec3 *Vec3::add(Vec3 *out, Vec3 *other) {
	Vec3 result;

	result._x = other->_x + _x;
	result._y = other->_y + _y;
	result._z = other->_z + _z;
	*out = result;
	return out;
}

Vec3 *Vec3::sub(Vec3 *out, Vec3 *other) {
	Vec3 result;

	result._x = _x - other->_x;
	result._y = _y - other->_y;
	result._z = _z - other->_z;
	*out = result;
	return out;
}

Vec3 *Vec3::addAssign(Vec3 *other) {
	_x = other->_x + _x;
	_y = other->_y + _y;
	_z = other->_z + _z;
	return this;
}

Vec3 *Vec3::subAssign(Vec3 *other) {
	_x = _x - other->_x;
	_y = _y - other->_y;
	_z = _z - other->_z;
	return this;
}

Vec3 *Vec3::mulMat3(Matrix3 *matrix) {
	float newX = matrix->_m[2] * _z + matrix->_m[1] * _y + matrix->_m[0] * _x;
	float newY = matrix->_m[5] * _z + matrix->_m[3] * _x + matrix->_m[4] * _y;
	float partial = matrix->_m[8] * _z + matrix->_m[6] * _x;
	float lastTerm = matrix->_m[7] * _y;

	_y = newY;
	_z = partial + lastTerm;
	_x = newX;
	return this;
}

Vec3 *Vec3::mulMat3To(Vec3 *out, Matrix3 *matrix) {
	Vec3 result;

	result._x = matrix->_m[2] * _z + matrix->_m[1] * _y + matrix->_m[0] * _x;
	result._y = matrix->_m[5] * _z + matrix->_m[3] * _x + matrix->_m[4] * _y;
	result._z = matrix->_m[8] * _z + matrix->_m[6] * _x + matrix->_m[7] * _y;
	*out = result;
	return out;
}

Vec3 *Vec3::mulMat3TransposedTo(Vec3 *out, Matrix3 *matrix) {
	Vec3 result;

	result._x = matrix->_m[6] * _z + matrix->_m[3] * _y + matrix->_m[0] * _x;
	result._y = matrix->_m[7] * _z + matrix->_m[1] * _x + matrix->_m[4] * _y;
	result._z = matrix->_m[8] * _z + matrix->_m[2] * _x + matrix->_m[5] * _y;
	*out = result;
	return out;
}

Vec3 *Vec3::cross(Vec3 *out, Vec3 *other) {
	Vec3 result;

	result._x = _y * other->_z - _z * other->_y;
	result._y = _z * other->_x - _x * other->_z;
	result._z = _x * other->_y - _y * other->_x;
	*out = result;
	return out;
}

Vec3 *Vec3::scale(Vec3 *out, float factor) {
	Vec3 result;

	result._x = factor * _x;
	result._y = factor * _y;
	result._z = factor * _z;
	*out = result;
	return out;
}

Vec3 *Vec3::min(Vec3 *out, Vec3 *other) {
	Vec3 result;

	if (_x >= other->_x)
		result._x = other->_x;
	else
		result._x = _x;

	if (_y >= other->_y)
		result._y = other->_y;
	else
		result._y = _y;

	if (_z >= other->_z)
		result._z = other->_z;
	else
		result._z = _z;

	*out = result;
	return out;
}

Vec3 *Vec3::max(Vec3 *out, Vec3 *other) {
	Vec3 result;

	if (_x <= other->_x)
		result._x = other->_x;
	else
		result._x = _x;

	if (_y <= other->_y)
		result._y = other->_y;
	else
		result._y = _y;

	if (_z <= other->_z)
		result._z = other->_z;
	else
		result._z = _z;

	*out = result;
	return out;
}

Vec3 *Vec3::minAssign(Vec3 *other) {
	if (_x >= other->_x)
		_x = other->_x;

	if (_y >= other->_y)
		_y = other->_y;

	if (_z >= other->_z)
		_z = other->_z;

	return this;
}

Vec3 *Vec3::maxAssign(Vec3 *other) {
	if (_x <= other->_x)
		_x = other->_x;

	if (_y <= other->_y)
		_y = other->_y;

	if (_z <= other->_z)
		_z = other->_z;

	return this;
}

double Vec3::dot(Vec3 *other) {
	return other->_z * _z + other->_y * _y + other->_x * _x;
}

double Vec3::distance(Vec3 *other) {
	float dx = _x - other->_x;
	float dy = _y - other->_y;
	float dz = _z - other->_z;
	float squared = dz * dz + dy * dy + dx * dx;

	if (squared == 0.0f)
		return 0.0;

	return (float)sqrt((double)squared);
}

int Vec3::isEqual(Vec3 *other) {
	return _x == other->_x && _y == other->_y && _z == other->_z;
}

Vec3 *Vec3::normalizeTo(Vec3 *out) {
	Vec3 result;
	float squared = _x * _x + _y * _y + _z * _z;
	float inverse;

	if (squared == 0.0f) {
		inverse = 0.0f;
	} else {
		inverse = (float)sqrt((double)squared);

		if (inverse > 0.0f)
			inverse = 1.0f / inverse;
	}

	result._x = inverse * _x;
	result._y = inverse * _y;
	result._z = inverse * _z;

	if (fabs((double)result._x) == 1.0) {
		result._z = 0.0f;
		result._y = 0.0f;
	}

	if (fabs((double)result._y) == 1.0) {
		result._z = 0.0f;
		result._x = 0.0f;
	}

	if (fabs((double)result._z) == 1.0) {
		result._y = 0.0f;
		result._x = 0.0f;
	}

	*out = result;
	return out;
}

Vec3 *Vec3::negateTo(Vec3 *out) {
	Vec3 result;

	result._x = -_x;
	result._y = -_y;
	result._z = -_z;
	*out = result;
	return out;
}

Matrix3 *Vec3::mulMat3Swapped(Matrix3 *matrix, Vec3 *out) {
	out->_x = matrix->_m[2] * _z + matrix->_m[1] * _y + matrix->_m[0] * _x;
	out->_y = matrix->_m[5] * _z + matrix->_m[3] * _x + matrix->_m[4] * _y;
	out->_z = matrix->_m[8] * _z + matrix->_m[6] * _x + matrix->_m[7] * _y;
	return matrix;
}

void Vec3::mulMat3TransposedSwapped(Matrix3 *matrix, Vec3 *out) {
	out->_x = matrix->_m[6] * _z + matrix->_m[3] * _y + matrix->_m[0] * _x;
	out->_y = matrix->_m[7] * _z + matrix->_m[1] * _x + matrix->_m[4] * _y;
	out->_z = matrix->_m[8] * _z + matrix->_m[2] * _x + matrix->_m[5] * _y;
}

int32 getLowestBitIndex(int32 value) {
	int32 result = 0;
	int32 bits = value;

	if ((value & 1) == 0) {
		bool equal = false;

		while (true) {
			equal = result == 32;

			if (result >= 32)
				break;

			bits >>= 1;
			result++;

			if ((bits & 1) != 0) {
				equal = result == 32;
				break;
			}
		}

		if (equal)
			return 0;
	}

	return result;
}

float *makeMatrix4x4(float *rotation, float *translation, float *out) {
	out[0] = rotation[0];
	out[4] = rotation[1];
	out[8] = rotation[2];
	out[1] = rotation[3];
	out[5] = rotation[4];
	out[9] = rotation[5];
	out[2] = rotation[6];
	out[6] = rotation[7];
	out[10] = rotation[8];
	out[3] = 0.0f;
	out[7] = 0.0f;
	out[11] = 0.0f;
	out[12] = translation[0];
	out[13] = translation[1];
	out[14] = translation[2];
	out[15] = 1.0f;
	return out;
}

int Cpu::getTransformVariant() {
	return 1;
}

void VertexTransform::projectVertices(E3dApi *api, float *matrix, float *translation, int32 count, float *source, void *output) {
	ProjectedVertex *out = (ProjectedVertex *)output;

	if (count < 1) {
		warning("VertexTransform::projectVertices(): vertex count %d", count);
		return;
	}

	do {
		float partial = matrix[0] * source[0];

		partial = matrix[1] * source[1] + partial;
		out->x = matrix[2] * source[2] + partial + translation[0];
		partial = matrix[3] * source[0];
		partial = matrix[4] * source[1] + partial;
		out->y = matrix[5] * source[2] + partial + translation[1];
		partial = matrix[6] * source[0];
		partial = matrix[7] * source[1] + partial;
		out->w = matrix[8] * source[2] + partial + translation[2];

		float inverse = 1.0f / out->w;

		out->outcode = 0;
		out->w = inverse;
		out->x = out->x * out->w + api->_viewport.centerX;
		out->y = out->y * out->w + api->_viewport.centerY;
		source += 3;
		out++;
		count--;
	} while (count > 0);
}

void VertexTransform::projectVerticesClipped(E3dApi *api, float *matrix, float *translation, int32 count, float *source, void *output) {
	ProjectedVertex *out = (ProjectedVertex *)output;

	if (count < 1) {
		warning("VertexTransform::projectVerticesClipped(): vertex count %d", count);
		return;
	}

	do {
		float partial = matrix[0] * source[0];

		partial = matrix[1] * source[1] + partial;
		out->x = matrix[2] * source[2] + partial + translation[0];
		partial = matrix[3] * source[0];
		partial = matrix[4] * source[1] + partial;
		out->y = matrix[5] * source[2] + partial + translation[1];
		partial = matrix[6] * source[0];
		partial = matrix[7] * source[1] + partial;
		out->w = matrix[8] * source[2] + partial + translation[2];
		out->outcode = 16;

		if (floatBits(out->w) > floatBits(api->_currentClipFront)) {
			out->w = 1.0f / out->w;
			out->x = out->x * out->w + api->_viewport.centerX;
			out->y = out->y * out->w + api->_viewport.centerY;

			int32 xBits = floatBits(out->x);
			int32 yBits = floatBits(out->y);
			int32 code = 0;

			if (xBits < floatBits(api->_viewport.x0))
				code |= 1;

			if (xBits >= floatBits(api->_viewport.x1))
				code |= 2;

			if (yBits >= floatBits(api->_viewport.y1))
				code |= 8;

			if (yBits < floatBits(api->_viewport.y0))
				code |= 4;

			out->outcode = code;
		}

		source += 3;
		out++;
		count--;
	} while (count > 0);
}

void Vector4::clamp(float low, float high) {
	float value;

	if (_w >= low)
		value = _w;
	else
		value = low;

	_w = value;

	if (value > high)
		value = high;

	_w = value;

	if (_x >= low)
		value = _x;
	else
		value = low;

	_x = value;

	if (value > high)
		value = high;

	_x = value;

	if (_y >= low)
		value = _y;
	else
		value = low;

	_y = value;

	if (value > high)
		value = high;

	_y = value;

	if (_z >= low)
		value = _z;
	else
		value = low;

	_z = value;

	if (value > high)
		value = high;

	_z = value;
}

float *AnimationTrack::computeTcbFactors(float *previous, float *current, float *next, float *out) {
	float span = (next[0] - previous[0]) * 0.5f;
	float previousRatio = (current[0] - previous[0]) / span;
	float nextRatio = (next[0] - current[0]) / span;
	float continuity = (float)fabs((double)current[2]);
	float previousMix = continuity + previousRatio - continuity * previousRatio;
	float nextMix = continuity + nextRatio - continuity * nextRatio;
	float continuityFactor = 1.0f - current[2];
	float tensionFactor = (1.0f - current[1]) * 0.5f;
	float biasFactor = 1.0f - current[3];
	float biasInverse = 2.0f - biasFactor;
	float leading = tensionFactor * continuityFactor;
	float trailing = (2.0f - continuityFactor) * tensionFactor;

	out[0] = leading * biasInverse * previousMix;
	out[1] = trailing * biasFactor * previousMix;
	out[2] = trailing * biasInverse * nextMix;
	out[3] = leading * biasFactor * nextMix;
	return out;
}

int32 makeLookAtMatrix(float *out, float *eye, float *target, float *up) {
	Vec3 scratchA;
	Vec3 scratchB;
	float forward[3];
	float side[3];
	float *result;

	float dz = target[2] - eye[2];
	float dy = target[1] - eye[1];
	float dx = target[0] - eye[0];

	result = scratchA.set(dx, dy, dz);
	forward[0] = result[0];
	forward[1] = result[1];
	forward[2] = result[2];

	float length = (float)sqrt(lengthSquared(forward));

	if (length < 1.0e-6f)
		return kInvalidArgument;

	forward[0] = forward[0] / length;
	forward[1] = forward[1] / length;
	forward[2] = forward[2] / length;

	float along = forward[2] * up[2] + forward[1] * up[1] + forward[0] * up[0];
	float projectedZ = forward[2] * along;
	float projectedY = forward[1] * along;
	float projectedX = forward[0] * along;

	result = scratchB.set(projectedX, projectedY, projectedZ);
	scratchA._x = result[0];
	scratchA._z = result[2];
	scratchA._y = result[1];

	float orthoZ = up[2] - scratchA._z;
	float orthoY = up[1] - scratchA._y;
	float orthoX = up[0] - scratchA._x;

	result = scratchA.set(orthoX, orthoY, orthoZ);
	side[0] = result[0];
	side[1] = result[1];
	side[2] = result[2];

	float sideLength = (float)sqrt(lengthSquared(side));

	if (sideLength < 1.0e-6f) {
		float firstZ = forward[2] * forward[1];
		float firstY = forward[1] * forward[1];
		float firstX = forward[0] * forward[1];

		result = scratchB.set(firstX, firstY, firstZ);
		scratchA._x = result[0];
		scratchA._z = result[2];
		scratchA._y = result[1];

		float negatedZ = -scratchA._z;
		float oneMinusY = 1.0f - scratchA._y;
		float negatedX = -scratchA._x;

		result = scratchA.set(negatedX, oneMinusY, negatedZ);
		side[0] = result[0];
		side[1] = result[1];
		side[2] = result[2];
		sideLength = (float)sqrt((double)(side[2] * side[2] + side[1] * side[1] + side[0] * side[0]));

		if (sideLength < 1.0e-6f) {
			float secondZ = forward[2] * forward[2];
			float secondY = forward[2] * forward[1];
			float secondX = forward[0] * forward[2];

			result = scratchB.set(secondX, secondY, secondZ);
			scratchA._z = result[2];
			scratchA._y = result[1];

			float oneMinusZ = 1.0f - scratchA._z;

			scratchA._x = result[0];

			float negatedSecondY = -result[1];
			float negatedSecondX = -result[0];

			result = scratchA.set(negatedSecondX, negatedSecondY, oneMinusZ);
			side[0] = result[0];
			side[1] = result[1];
			side[2] = result[2];
			sideLength = (float)sqrt(lengthSquared(side));

			if (sideLength < 1.0e-6f)
				return kInvalidArgument;
		}
	}

	side[0] = side[0] / sideLength;
	side[1] = side[1] / sideLength;
	side[2] = side[2] / sideLength;
	scratchA._x = side[1] * forward[2] - side[2] * forward[1];
	scratchA._y = side[2] * forward[0] - side[0] * forward[2];
	scratchA._z = side[0] * forward[1] - side[1] * forward[0];
	makeIdentity4x4(out);
	out[0] = scratchA._x;
	out[1] = side[0];
	out[2] = forward[0];
	out[4] = scratchA._y;
	out[5] = side[1];
	out[6] = forward[1];
	out[8] = scratchA._z;
	out[9] = side[2];
	out[10] = forward[2];
	out[12] = -(scratchA._x * eye[0] + scratchA._z * eye[2] + scratchA._y * eye[1]);
	out[13] = (float)-dot3(eye, side);
	out[14] = (float)-dot3(eye, forward);
	return 0;
}

int32 makeProjectionMatrix(float *out, float fieldOfView, float aspect, float nearPlane, float farPlane) {
	float depth = farPlane - nearPlane;

	if (fabs((double)depth) < 0.009999999776482582)
		return kInvalidArgument;

	float halfAngle = fieldOfView * 0.5f;
	double sine = sin((double)halfAngle);

	if (fabs(sine) < 0.009999999776482582)
		return kInvalidArgument;

	memset(out, 0, 16 * sizeof(float));
	out[11] = 1.0f;

	float scaleZ = farPlane / depth;

	out[10] = scaleZ;

	float cotangent = (float)(cos((double)halfAngle) / sine);

	out[0] = cotangent * aspect;
	out[5] = cotangent;
	out[14] = -(scaleZ * nearPlane);
	return 0;
}

void makeRotationX(float *out, float angle) {
	float cosine = (float)cos((double)angle);

	out[7] = 0.0f;
	out[4] = 0.0f;
	out[3] = 0.0f;
	out[2] = 0.0f;
	out[1] = 0.0f;
	out[14] = 0.0f;
	out[13] = 0.0f;
	out[12] = 0.0f;
	out[11] = 0.0f;
	out[8] = 0.0f;
	out[15] = 1.0f;
	out[0] = 1.0f;
	out[5] = cosine;

	float sine = (float)sin((double)angle);

	out[6] = sine;
	out[9] = -sine;
	out[10] = cosine;
}

void makeRotationY(float *out, float angle) {
	float cosine = (float)cos((double)angle);

	out[7] = 0.0f;
	out[6] = 0.0f;
	out[4] = 0.0f;
	out[3] = 0.0f;
	out[1] = 0.0f;
	out[14] = 0.0f;
	out[13] = 0.0f;
	out[12] = 0.0f;
	out[11] = 0.0f;
	out[9] = 0.0f;
	out[15] = 1.0f;
	out[5] = 1.0f;
	out[0] = cosine;

	float sine = (float)sin((double)angle);

	out[2] = -sine;
	out[8] = sine;
	out[10] = cosine;
}

void makeRotationZ(float *out, float angle) {
	float cosine = (float)cos((double)angle);

	out[7] = 0.0f;
	out[6] = 0.0f;
	out[3] = 0.0f;
	out[2] = 0.0f;
	out[14] = 0.0f;
	out[13] = 0.0f;
	out[12] = 0.0f;
	out[11] = 0.0f;
	out[9] = 0.0f;
	out[8] = 0.0f;
	out[15] = 1.0f;
	out[10] = 1.0f;
	out[0] = cosine;

	float sine = (float)sin((double)angle);

	out[1] = sine;
	out[4] = -sine;
	out[5] = cosine;
}

float *Vec3::set(float newX, float newY, float newZ) {
	_x = newX;
	_y = newY;
	_z = newZ;
	return &_x;
}

double lengthSquared(float *vector) {
	return vector[0] * vector[0] + vector[1] * vector[1] + vector[2] * vector[2];
}

double dot3(float *first, float *second) {
	return first[2] * second[2] + first[1] * second[1] + first[0] * second[0];
}

float *makeIdentity4x4(float *out) {
	out[7] = 0.0f;
	out[6] = 0.0f;
	out[4] = 0.0f;
	out[3] = 0.0f;
	out[2] = 0.0f;
	out[1] = 0.0f;
	out[14] = 0.0f;
	out[13] = 0.0f;
	out[12] = 0.0f;
	out[11] = 0.0f;
	out[9] = 0.0f;
	out[8] = 0.0f;
	out[15] = 1.0f;
	out[10] = 1.0f;
	out[5] = 1.0f;
	out[0] = 1.0f;
	return out;
}

char *Quaternion::toString(char *buffer) {
	if (buffer == nullptr) {
		warning("Quaternion::toString(): no destination buffer");
		return nullptr;
	}

	snprintf(buffer, kToStringCapacity, "Q:(%.3f,%.3f,%.3f, %.3f)", (double)_x, (double)_y, (double)_z, (double)_w);
	return buffer;
}

float *Quaternion::setAxisAngle(float *axis, float angle) {
	float half = angle * 0.5f;
	float sine = (float)sin((double)half);

	_w = (float)cos((double)half);
	_x = sine * axis[0];
	_y = sine * axis[1];
	_z = sine * axis[2];
	return axis;
}

double Quaternion::length() {
	return (float)sqrt((double)(_x * _x + _y * _y + _z * _z + _w * _w));
}

void Quaternion::scale(float factor) {
	_w = factor * _w;
	_x = factor * _x;
	_y = factor * _y;
	_z = factor * _z;
}

void Quaternion::normalize() {
	float inverse = 1.0f / (float)length();

	scale(inverse);
}

void Quaternion::assignSum(float *left, float *right) {
	_w = left[3] + right[3];
	_x = left[0] + right[0];
	_y = left[1] + right[1];
	_z = left[2] + right[2];
}

void Quaternion::assignDifference(float *left, float *right) {
	_w = left[3] - right[3];
	_x = left[0] - right[0];
	_y = left[1] - right[1];
	_z = left[2] - right[2];
}

void Quaternion::addAssign(float *other) {
	_w = other[3] + _w;
	_x = other[0] + _x;
	_y = other[1] + _y;
	_z = other[2] + _z;
}

void Quaternion::subtractAssign(float *other) {
	_w = _w - other[3];
	_x = _x - other[0];
	_y = _y - other[1];
	_z = _z - other[2];
}

int Quaternion::multiply(float *left, float *right) {
	Quaternion result;

	result._w = right[3] * left[3] - left[0] * right[0] - right[1] * left[1] - right[2] * left[2];
	result._x = left[0] * right[3] + right[0] * left[3] + right[2] * left[1] - right[1] * left[2];
	result._y = left[1] * right[3] + left[2] * right[0] + right[1] * left[3] - right[2] * left[0];
	result._z = left[2] * right[3] + right[2] * left[3] + right[1] * left[0] - left[1] * right[0];
	*this = result;
	return floatBits(result._z);
}

int Quaternion::divide(float *dividend, float *divisor) {
	Quaternion conjugate;
	Quaternion numerator;
	Quaternion denominator;

	conjugate._x = -divisor[0];
	conjugate._y = -divisor[1];
	conjugate._z = -divisor[2];
	conjugate._w = divisor[3];
	numerator.multiply(dividend, &conjugate._x);

	int result = denominator.multiply(&conjugate._x, &conjugate._x);

	_w = numerator._w / denominator._w;
	_x = numerator._x / denominator._w;
	_y = numerator._y / denominator._w;
	_z = numerator._z / denominator._w;
	return result;
}

void Quaternion::squareAssign() {
	float doubled = _w + _w;

	_w = _w * _w - _x * _x - _y * _y - _z * _z;
	_x = doubled * _x;
	_y = doubled * _y;
	_z = doubled * _z;
}

void Quaternion::applyHalfAngleMapping() {
	float planar = (float)sqrt((double)(_x * _x + _y * _y + _w * _w));
	float inverse;

	if (planar == 0.0f)
		inverse = 1.0f;
	else
		inverse = 1.0f / planar;

	float scaledW = inverse * _w;
	float scaledX = inverse * _x;
	float scaledZ = inverse * _z;
	float ratio = 1.0f / (float)sqrt((double)(scaledX * scaledX + scaledW * scaledW));
	float lower = (float)sqrt((double)((1.0f - scaledZ) * 0.5f));
	float root = (float)sqrt((double)inverse);
	float factor = lower * ratio * root;

	_w = scaledW * factor;
	_x = scaledX * factor;
	_y = (float)sqrt((double)((scaledZ + 1.0f) * 0.5f)) * root;
}

double Quaternion::cosAngle(float *other) {
	Quaternion *otherQuaternion = (Quaternion *)other;
	float otherLength = (float)otherQuaternion->length();
	float inverseLength = 1.0f / ((float)length() * otherLength);
	float dotProduct = other[3] * _w + other[2] * _z + other[1] * _y + other[0] * _x;

	return inverseLength * dotProduct;
}

double Quaternion::dot(float *other) {
	return other[3] * _w + other[2] * _z + other[1] * _y + other[0] * _x;
}

void Quaternion::setLength(float newLength) {
	float current = (float)length();

	if (current == 0.0f) {
		_z = 0.0f;
		_y = 0.0f;
		_x = 0.0f;
		_w = 1.0f;
	} else {
		float factor = newLength / current;

		scale(factor);
	}
}

int Quaternion::equals(float *other) {
	return _w == other[3] && _x == other[0] && _y == other[1] && _z == other[2];
}

void Quaternion::invert() {
	float squared = _x * _x + _y * _y + _z * _z + _w * _w;
	float inverse;

	if (squared == 1.0f)
		inverse = 1.0f;
	else
		inverse = 1.0f / squared;

	_w = inverse * _w;
	_x = -(inverse * _x);
	_y = -(inverse * _y);
	_z = -(inverse * _z);
}

int Quaternion::conjugateNormalized() {
	normalize();
	_x = -_x;
	_y = -_y;
	_z = -_z;
	return 0;
}

void Quaternion::exp() {
	float vectorLength = (float)sqrt((double)(_x * _x + _y * _y + _z * _z));
	float factor;

	if (vectorLength <= 0.0f)
		factor = 1.0f;
	else
		factor = (float)(sin((double)vectorLength) / vectorLength);

	_w = (float)cos((double)vectorLength);
	_x = factor * _x;
	_y = factor * _y;
	_z = factor * _z;
}

void Quaternion::log() {
	double angle;

	if (_w == 0.0f) {
		angle = (double)1.5707964f;
	} else {
		float quotient = (float)sqrt((double)(_x * _x + _y * _y + _z * _z)) / _w;

		angle = atan2((double)quotient, 1.0);
	}

	_w = 0.0f;
	_x = (float)(angle * _x);
	_y = (float)(angle * _y);
	_z = (float)(angle * _z);
}

void Quaternion::logDifference(float *from, float *to) {
	Quaternion difference;
	Quaternion inverse;

	inverse._x = from[0];
	inverse._y = from[1];
	inverse._z = from[2];
	inverse._w = from[3];
	inverse.invert();
	difference.multiply(&inverse._x, to);

	float vectorLength = (float)sqrt((double)(difference._z * difference._z + difference._y * difference._y + difference._x * difference._x));
	float cosine = (float)((Quaternion *)from)->cosAngle(to);
	double angle;

	if (cosine == 0.0f)
		angle = (double)1.5707964f;
	else
		angle = atan2((double)(vectorLength / cosine), 1.0);

	if (vectorLength != 0.0f)
		angle = (double)(float)(angle / vectorLength);

	_w = 0.0f;
	_x = (float)(angle * difference._x);
	_y = (float)(angle * difference._y);
	_z = (float)(angle * difference._z);
}

void Quaternion::slerp(float *from, float *to, float spinTurns, float amount) {
	float weightA;
	float weightB;
	float cosine = (float)((Quaternion *)from)->dot(to);

	if ((double)(1.0f - (float)fabs((double)cosine)) >= 0.000001) {
		double angle = acos((double)cosine);
		float sine = (float)sin(angle);

		if (sine == 0.0f) {
			weightA = amount;
			weightB = amount;
		} else {
			float spun = (float)((double)spinTurns * 3.141592653589793);
			float swept = (float)(spun + angle) * amount;

			weightA = (float)(sin((double)(float)(angle - swept)) / sine);
			weightB = (float)(sin((double)swept) / sine);
		}
	} else {
		weightA = 1.0f - amount;
		weightB = amount;
	}

	_x = weightA * from[0] + weightB * to[0];
	_y = weightB * to[1] + weightA * from[1];
	_z = weightB * to[2] + weightA * from[2];
	_w = weightB * to[3] + weightA * from[3];
}

float *Quaternion::toMatrix(float *matrix) {
	float x2 = _x + _x;
	float y2 = _y + _y;
	float z2 = _z + _z;
	float wx = x2 * _w;
	float wy = y2 * _w;
	float wz = z2 * _w;
	float xx = x2 * _x;
	float xy = y2 * _x;
	float xz = z2 * _x;
	float yy = y2 * _y;
	float yz = z2 * _y;
	float zz = z2 * _z;

	matrix[0] = 1.0f - (zz + yy);
	matrix[1] = xy - wz;
	matrix[2] = xz + wy;
	matrix[3] = xy + wz;
	matrix[4] = 1.0f - (zz + xx);
	matrix[5] = yz - wx;
	matrix[6] = xz - wy;
	matrix[7] = yz + wx;
	matrix[8] = 1.0f - (yy + xx);
	return matrix;
}

} // End of namespace E3d
} // End of namespace ZeroComico

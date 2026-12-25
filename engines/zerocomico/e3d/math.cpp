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

namespace {

const int32 kInvalidArgument = (int32)0x80070057;
const int32 kToStringCapacity = 64;

int32 floatBits(float value) {
	int32 bits;

	memcpy(&bits, &value, sizeof(bits));
	return bits;
}

} // End of anonymous namespace

VertexTransform::VertexTransform() {
	projectVerticesFn = nullptr;
	projectVerticesClippedFn = nullptr;
	transformVerticesFn = nullptr;
}

int VertexTransform::selectVariant() {
	projectVerticesFn = projectVerticesScalar;
	projectVerticesClippedFn = projectVerticesClippedScalar;
	transformVerticesFn = transformVerticesScalar;

	int variant = Cpu::getTransformVariant();

	if (variant == 1 || (variant > 2 && variant <= 4)) {
		projectVerticesFn = projectVertices;
		projectVerticesClippedFn = projectVerticesClipped;
		transformVerticesFn = transformVerticesScalar;
	}

	return 10;
}

float *Vector4::scale(float *out, float factor) {
	float result[4];

	result[0] = factor * x;
	result[1] = factor * y;
	result[2] = factor * z;
	result[3] = factor * w;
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
		float inverse = 1.0f / sum->z;
		float px = sum->x;
		float py = sum->y;

		vertex++;
		count--;
		out->w = inverse;
		out->x = inverse * px + api->viewport.centerX;
		out->y = inverse * py + api->viewport.centerY;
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

		out->x = sum->x;
		out->y = sum->y;
		out->w = sum->z;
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

		if (point.z > api->currentClipFront) {
			float inverse = 1.0f / point.z;

			out->w = inverse;

			float px = inverse * point.x + api->viewport.centerX;

			out->x = px;

			float py = inverse * point.y + api->viewport.centerY;

			out->outcode = 0;
			out->y = py;

			if (px < api->viewport.x0)
				out->outcode |= 1;

			if (px > api->viewport.x1)
				out->outcode |= 2;

			if (py < api->viewport.y0)
				out->outcode |= 4;

			if (py > api->viewport.y1)
				out->outcode |= 8;
		} else {
			out->outcode = 16;
			out->x = point.x;
			out->y = point.y;
			out->w = point.z;
		}

		out++;
		vertex++;
		count--;
	}
}

void Matrix3::normalizeRows(float *destination) {
	Vec3 temp;
	Vec3 *row = (Vec3 *)destination;

	*row = *((Vec3 *)&m[0])->normalizeTo(&temp);
	*(row + 1) = *((Vec3 *)&m[3])->normalizeTo(&temp);
	*(row + 2) = *((Vec3 *)&m[6])->normalizeTo(&temp);
}

void Matrix3::normalizeRowsTo(float *destination) {
	Vec3 temp;
	float result[9];
	Vec3 *row;

	row = ((Vec3 *)&m[0])->normalizeTo(&temp);
	result[0] = row->x;
	result[1] = row->y;
	result[2] = row->z;
	row = ((Vec3 *)&m[3])->normalizeTo(&temp);
	result[3] = row->x;
	result[4] = row->y;
	result[5] = row->z;
	row = ((Vec3 *)&m[6])->normalizeTo(&temp);
	result[6] = row->x;
	result[7] = row->y;
	result[8] = row->z;
	memcpy(destination, result, sizeof(result));
}

void Matrix3::scaleColumns(float *scales) {
	m[0] = scales[0] * m[0];
	m[1] = m[1] * scales[1];
	m[2] = m[2] * scales[2];
	m[3] = m[3] * scales[0];
	m[4] = m[4] * scales[1];
	m[5] = m[5] * scales[2];
	m[6] = m[6] * scales[0];
	m[7] = m[7] * scales[1];
	m[8] = m[8] * scales[2];
}

float *Matrix3::scaleDiagonal(float *scales) {
	m[0] = scales[0] * m[0];
	m[4] = scales[1] * m[4];
	m[8] = scales[2] * m[8];
	return scales;
}

float *Matrix3::multiply(float *a, float *b) {
	float result[9];

	result[0] = a[0] * b[0] + a[1] * b[3] + b[6] * a[2];
	result[1] = b[7] * a[2] + a[0] * b[1] + a[1] * b[4];
	result[2] = a[0] * b[2] + a[1] * b[5] + b[8] * a[2];
	result[3] = a[5] * b[6] + a[4] * b[3] + a[3] * b[0];
	result[4] = a[3] * b[1] + b[7] * a[5] + b[4] * a[4];
	result[5] = a[5] * b[8] + a[4] * b[5] + a[3] * b[2];
	result[6] = a[7] * b[3] + a[6] * b[0] + a[8] * b[6];
	result[7] = b[7] * a[8] + b[4] * a[7] + a[6] * b[1];
	result[8] = a[8] * b[8] + a[7] * b[5] + a[6] * b[2];
	memcpy(m, result, sizeof(result));
	return a;
}

float *Matrix3::multiplyInPlace(float *other) {
	float result[9];

	result[0] = other[3] * m[1] + other[0] * m[0] + m[2] * other[6];
	result[1] = other[4] * m[1] + other[7] * m[2] + other[1] * m[0];
	result[2] = other[8] * m[2] + other[2] * m[0] + other[5] * m[1];
	result[3] = other[3] * m[4] + m[3] * other[0] + other[6] * m[5];
	result[4] = other[7] * m[5] + other[4] * m[4] + other[1] * m[3];
	result[5] = other[8] * m[5] + other[5] * m[4] + other[2] * m[3];
	result[6] = m[8] * other[6] + m[7] * other[3] + other[0] * m[6];
	result[7] = m[8] * other[7] + m[7] * other[4] + other[1] * m[6];
	result[8] = other[2] * m[6] + m[8] * other[8] + m[7] * other[5];
	memcpy(m, result, sizeof(result));
	return m;
}

float *Matrix3::product(float *destination, float *other) {
	float result[9];

	result[0] = other[3] * m[1] + other[0] * m[0] + m[2] * other[6];
	result[1] = other[4] * m[1] + other[7] * m[2] + other[1] * m[0];
	result[2] = other[8] * m[2] + other[2] * m[0] + other[5] * m[1];
	result[3] = other[3] * m[4] + m[3] * other[0] + other[6] * m[5];
	result[4] = other[7] * m[5] + other[4] * m[4] + other[1] * m[3];
	result[5] = other[8] * m[5] + other[5] * m[4] + other[2] * m[3];
	result[6] = m[8] * other[6] + m[7] * other[3] + other[0] * m[6];
	result[7] = m[8] * other[7] + m[7] * other[4] + other[1] * m[6];
	result[8] = other[2] * m[6] + m[8] * other[8] + m[7] * other[5];
	memcpy(destination, result, sizeof(result));
	return destination;
}

float *Matrix3::add(float *destination, float *other) {
	float result[9];

	result[0] = other[0] + m[0];
	result[1] = other[1] + m[1];
	result[2] = other[2] + m[2];
	result[3] = other[3] + m[3];
	result[4] = other[4] + m[4];
	result[5] = other[5] + m[5];
	result[6] = other[6] + m[6];
	result[7] = other[7] + m[7];
	result[8] = other[8] + m[8];
	memcpy(destination, result, sizeof(result));
	return destination;
}

void Matrix3::addInPlace(float *other) {
	m[0] = other[0] + m[0];
	m[1] = other[1] + m[1];
	m[2] = other[2] + m[2];
	m[3] = other[3] + m[3];
	m[4] = other[4] + m[4];
	m[5] = other[5] + m[5];
	m[6] = other[6] + m[6];
	m[7] = other[7] + m[7];
	m[8] = other[8] + m[8];
}

float *Matrix3::subtract(float *destination, float *other) {
	float result[9];

	result[0] = m[0] - other[0];
	result[1] = m[1] - other[1];
	result[2] = m[2] - other[2];
	result[3] = m[3] - other[3];
	result[4] = m[4] - other[4];
	result[5] = m[5] - other[5];
	result[6] = m[6] - other[6];
	result[7] = m[7] - other[7];
	result[8] = m[8] - other[8];
	memcpy(destination, result, sizeof(result));
	return destination;
}

void Matrix3::subtractInPlace(float *other) {
	m[0] = m[0] - other[0];
	m[1] = m[1] - other[1];
	m[2] = m[2] - other[2];
	m[3] = m[3] - other[3];
	m[4] = m[4] - other[4];
	m[5] = m[5] - other[5];
	m[6] = m[6] - other[6];
	m[7] = m[7] - other[7];
	m[8] = m[8] - other[8];
}

void *Matrix3::transpose(void *destination) {
	float result[9];

	result[0] = m[0];
	result[1] = m[3];
	result[2] = m[6];
	result[3] = m[1];
	result[4] = m[4];
	result[5] = m[7];
	result[6] = m[2];
	result[7] = m[5];
	result[8] = m[8];
	memcpy(destination, result, sizeof(result));
	return destination;
}

float *Matrix3::negate(float *destination) {
	float result[9];

	result[0] = -m[0];
	result[1] = -m[1];
	result[2] = -m[2];
	result[3] = -m[3];
	result[4] = -m[4];
	result[5] = -m[5];
	result[6] = -m[6];
	result[7] = -m[7];
	result[8] = -m[8];
	memcpy(destination, result, sizeof(result));
	return destination;
}

int Matrix3::setIdentity() {
	m[0] = 1.0f;
	m[1] = 0.0f;
	m[2] = 0.0f;
	m[3] = 0.0f;
	m[4] = 1.0f;
	m[5] = 0.0f;
	m[6] = 0.0f;
	m[7] = 0.0f;
	m[8] = 1.0f;
	return 0;
}

int Matrix3::setZero() {
	m[0] = 0.0f;
	m[1] = 0.0f;
	m[2] = 0.0f;
	m[3] = 0.0f;
	m[4] = 0.0f;
	m[5] = 0.0f;
	m[6] = 0.0f;
	m[7] = 0.0f;
	m[8] = 0.0f;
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

	m[0] = sinCsinBsinA + cosCcosB;
	m[1] = sinBsinAcosC - sinCcosB;
	m[2] = (float)(sinB * cosA);
	m[3] = (float)(sinC * cosA);
	m[4] = cosC * cosA;
	m[5] = (float)-sinA;
	m[6] = sinCcosBsinA - cosCsinB;
	m[7] = cosCcosBsinA + sinCsinB;
	m[8] = cosB * cosA;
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

	m[0] = xx + cosine - xx * cosine;
	m[1] = sz + xy;
	m[2] = xz - sy;
	m[3] = xy - sz;
	m[4] = yy + cosine - yy * cosine;
	m[5] = sx + yz;
	m[6] = sy + xz;
	m[7] = yz - sx;
	m[8] = zz + cosine - zz * cosine;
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
		float px = sum->x;
		float py = sum->y;
		float pz = sum->z;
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

			float px = inverse * scale[0] * source[0] + api->viewport.centerX;

			out->x = px;

			float py = scale[1] * source[1] * out->w + api->viewport.centerY;

			out->outcode = 0;
			out->y = py;

			if (px < api->viewport.x0)
				out->outcode |= 1;

			if (px > api->viewport.x1)
				out->outcode |= 2;

			if (py < api->viewport.y0)
				out->outcode |= 4;

			if (py > api->viewport.y1)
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

			float px = inverse * (*(point - 2) * scale[0]) + api->viewport.centerX;

			out->x = px;

			float py = *(point - 1) * scale[1] * out->w + api->viewport.centerY;

			out->outcode = 0;
			out->y = py;

			if (px < api->viewport.x0)
				out->outcode |= 1;

			if (px > api->viewport.x1)
				out->outcode |= 2;

			if (py < api->viewport.y0)
				out->outcode |= 4;

			if (py > api->viewport.y1)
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
	memcpy(&r, &red, sizeof(r));
	memcpy(&g, &green, sizeof(g));
	memcpy(&b, &blue, sizeof(b));
	memcpy(&a, &alpha, sizeof(a));
	return blue;
}

int Color4::reset() {
	b = 0.0f;
	g = 0.0f;
	r = 0.0f;
	a = 1.0f;
	return 0;
}

void Color3::clamp(float low, float high) {
	float value;

	if (r >= low)
		value = r;
	else
		value = low;

	r = value;

	if (value > high)
		value = high;

	r = value;

	if (g >= low)
		value = g;
	else
		value = low;

	g = value;

	if (value > high)
		value = high;

	g = value;

	if (b >= low)
		value = b;
	else
		value = low;

	b = value;

	if (value > high)
		value = high;

	b = value;
}

Vec3 *Color3::scale(Vec3 *out, float factor) {
	return reinterpret_cast<Vec3 *>(this)->scale(out, factor);
}

char *Vec3::toString(char *buffer) {
	if (buffer == nullptr) {
		warning("Vec3::toString(): no destination buffer");
		return nullptr;
	}

	snprintf(buffer, kToStringCapacity, "V:(%.2f,%.2f,%.2f)", (double)x, (double)y, (double)z);
	return buffer;
}

Vec3 *Vec3::add(Vec3 *out, Vec3 *other) {
	Vec3 result;

	result.x = other->x + x;
	result.y = other->y + y;
	result.z = other->z + z;
	*out = result;
	return out;
}

Vec3 *Vec3::sub(Vec3 *out, Vec3 *other) {
	Vec3 result;

	result.x = x - other->x;
	result.y = y - other->y;
	result.z = z - other->z;
	*out = result;
	return out;
}

Vec3 *Vec3::addAssign(Vec3 *other) {
	x = other->x + x;
	y = other->y + y;
	z = other->z + z;
	return this;
}

Vec3 *Vec3::subAssign(Vec3 *other) {
	x = x - other->x;
	y = y - other->y;
	z = z - other->z;
	return this;
}

Vec3 *Vec3::mulMat3(Matrix3 *matrix) {
	float newX = matrix->m[2] * z + matrix->m[1] * y + matrix->m[0] * x;
	float newY = matrix->m[5] * z + matrix->m[3] * x + matrix->m[4] * y;
	float partial = matrix->m[8] * z + matrix->m[6] * x;
	float lastTerm = matrix->m[7] * y;

	y = newY;
	z = partial + lastTerm;
	x = newX;
	return this;
}

Vec3 *Vec3::mulMat3To(Vec3 *out, Matrix3 *matrix) {
	Vec3 result;

	result.x = matrix->m[2] * z + matrix->m[1] * y + matrix->m[0] * x;
	result.y = matrix->m[5] * z + matrix->m[3] * x + matrix->m[4] * y;
	result.z = matrix->m[8] * z + matrix->m[6] * x + matrix->m[7] * y;
	*out = result;
	return out;
}

Vec3 *Vec3::mulMat3TransposedTo(Vec3 *out, Matrix3 *matrix) {
	Vec3 result;

	result.x = matrix->m[6] * z + matrix->m[3] * y + matrix->m[0] * x;
	result.y = matrix->m[7] * z + matrix->m[1] * x + matrix->m[4] * y;
	result.z = matrix->m[8] * z + matrix->m[2] * x + matrix->m[5] * y;
	*out = result;
	return out;
}

Vec3 *Vec3::cross(Vec3 *out, Vec3 *other) {
	Vec3 result;

	result.x = y * other->z - z * other->y;
	result.y = z * other->x - x * other->z;
	result.z = x * other->y - y * other->x;
	*out = result;
	return out;
}

Vec3 *Vec3::scale(Vec3 *out, float factor) {
	Vec3 result;

	result.x = factor * x;
	result.y = factor * y;
	result.z = factor * z;
	*out = result;
	return out;
}

Vec3 *Vec3::min(Vec3 *out, Vec3 *other) {
	Vec3 result;

	if (x >= other->x)
		result.x = other->x;
	else
		result.x = x;

	if (y >= other->y)
		result.y = other->y;
	else
		result.y = y;

	if (z >= other->z)
		result.z = other->z;
	else
		result.z = z;

	*out = result;
	return out;
}

Vec3 *Vec3::max(Vec3 *out, Vec3 *other) {
	Vec3 result;

	if (x <= other->x)
		result.x = other->x;
	else
		result.x = x;

	if (y <= other->y)
		result.y = other->y;
	else
		result.y = y;

	if (z <= other->z)
		result.z = other->z;
	else
		result.z = z;

	*out = result;
	return out;
}

Vec3 *Vec3::minAssign(Vec3 *other) {
	if (x >= other->x)
		x = other->x;

	if (y >= other->y)
		y = other->y;

	if (z >= other->z)
		z = other->z;

	return this;
}

Vec3 *Vec3::maxAssign(Vec3 *other) {
	if (x <= other->x)
		x = other->x;

	if (y <= other->y)
		y = other->y;

	if (z <= other->z)
		z = other->z;

	return this;
}

double Vec3::dot(Vec3 *other) {
	return other->z * z + other->y * y + other->x * x;
}

double Vec3::distance(Vec3 *other) {
	float dx = x - other->x;
	float dy = y - other->y;
	float dz = z - other->z;
	float squared = dz * dz + dy * dy + dx * dx;

	if (squared == 0.0f)
		return 0.0;

	return (float)sqrt((double)squared);
}

int Vec3::isEqual(Vec3 *other) {
	return x == other->x && y == other->y && z == other->z;
}

Vec3 *Vec3::normalizeTo(Vec3 *out) {
	Vec3 result;
	float squared = x * x + y * y + z * z;
	float inverse;

	if (squared == 0.0f) {
		inverse = 0.0f;
	} else {
		inverse = (float)sqrt((double)squared);

		if (inverse > 0.0f)
			inverse = 1.0f / inverse;
	}

	result.x = inverse * x;
	result.y = inverse * y;
	result.z = inverse * z;

	if (fabs((double)result.x) == 1.0) {
		result.z = 0.0f;
		result.y = 0.0f;
	}

	if (fabs((double)result.y) == 1.0) {
		result.z = 0.0f;
		result.x = 0.0f;
	}

	if (fabs((double)result.z) == 1.0) {
		result.y = 0.0f;
		result.x = 0.0f;
	}

	*out = result;
	return out;
}

Vec3 *Vec3::negateTo(Vec3 *out) {
	Vec3 result;

	result.x = -x;
	result.y = -y;
	result.z = -z;
	*out = result;
	return out;
}

Matrix3 *Vec3::mulMat3Swapped(Matrix3 *matrix, Vec3 *out) {
	out->x = matrix->m[2] * z + matrix->m[1] * y + matrix->m[0] * x;
	out->y = matrix->m[5] * z + matrix->m[3] * x + matrix->m[4] * y;
	out->z = matrix->m[8] * z + matrix->m[6] * x + matrix->m[7] * y;
	return matrix;
}

void Vec3::mulMat3TransposedSwapped(Matrix3 *matrix, Vec3 *out) {
	out->x = matrix->m[6] * z + matrix->m[3] * y + matrix->m[0] * x;
	out->y = matrix->m[7] * z + matrix->m[1] * x + matrix->m[4] * y;
	out->z = matrix->m[8] * z + matrix->m[2] * x + matrix->m[5] * y;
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
		out->x = out->x * out->w + api->viewport.centerX;
		out->y = out->y * out->w + api->viewport.centerY;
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

		if (floatBits(out->w) > floatBits(api->currentClipFront)) {
			out->w = 1.0f / out->w;
			out->x = out->x * out->w + api->viewport.centerX;
			out->y = out->y * out->w + api->viewport.centerY;

			int32 xBits = floatBits(out->x);
			int32 yBits = floatBits(out->y);
			int32 code = 0;

			if (xBits < floatBits(api->viewport.x0))
				code |= 1;

			if (xBits >= floatBits(api->viewport.x1))
				code |= 2;

			if (yBits >= floatBits(api->viewport.y1))
				code |= 8;

			if (yBits < floatBits(api->viewport.y0))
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

	if (w >= low)
		value = w;
	else
		value = low;

	w = value;

	if (value > high)
		value = high;

	w = value;

	if (x >= low)
		value = x;
	else
		value = low;

	x = value;

	if (value > high)
		value = high;

	x = value;

	if (y >= low)
		value = y;
	else
		value = low;

	y = value;

	if (value > high)
		value = high;

	y = value;

	if (z >= low)
		value = z;
	else
		value = low;

	z = value;

	if (value > high)
		value = high;

	z = value;
}

float *AnimationTrack::computeTcbFactors(float *a, float *b, float *c, float *d) {
	float span = (c[0] - a[0]) * 0.5f;
	float previousRatio = (b[0] - a[0]) / span;
	float nextRatio = (c[0] - b[0]) / span;
	float continuity = (float)fabs((double)b[2]);
	float previousMix = continuity + previousRatio - continuity * previousRatio;
	float nextMix = continuity + nextRatio - continuity * nextRatio;
	float continuityFactor = 1.0f - b[2];
	float tensionFactor = (1.0f - b[1]) * 0.5f;
	float biasFactor = 1.0f - b[3];
	float biasInverse = 2.0f - biasFactor;
	float leading = tensionFactor * continuityFactor;
	float trailing = (2.0f - continuityFactor) * tensionFactor;

	d[0] = leading * biasInverse * previousMix;
	d[1] = trailing * biasFactor * previousMix;
	d[2] = trailing * biasInverse * nextMix;
	d[3] = leading * biasFactor * nextMix;
	return d;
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
	scratchA.x = result[0];
	scratchA.z = result[2];
	scratchA.y = result[1];

	float orthoZ = up[2] - scratchA.z;
	float orthoY = up[1] - scratchA.y;
	float orthoX = up[0] - scratchA.x;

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
		scratchA.x = result[0];
		scratchA.z = result[2];
		scratchA.y = result[1];

		float negatedZ = -scratchA.z;
		float oneMinusY = 1.0f - scratchA.y;
		float negatedX = -scratchA.x;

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
			scratchA.z = result[2];
			scratchA.y = result[1];

			float oneMinusZ = 1.0f - scratchA.z;

			scratchA.x = result[0];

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
	scratchA.x = side[1] * forward[2] - side[2] * forward[1];
	scratchA.y = side[2] * forward[0] - side[0] * forward[2];
	scratchA.z = side[0] * forward[1] - side[1] * forward[0];
	makeIdentity4x4(out);
	out[0] = scratchA.x;
	out[1] = side[0];
	out[2] = forward[0];
	out[4] = scratchA.y;
	out[5] = side[1];
	out[6] = forward[1];
	out[8] = scratchA.z;
	out[9] = side[2];
	out[10] = forward[2];
	out[12] = -(scratchA.x * eye[0] + scratchA.z * eye[2] + scratchA.y * eye[1]);
	out[13] = (float)-dot3(eye, side);
	out[14] = (float)-dot3(eye, forward);
	return 0;
}

int32 makeProjectionMatrix(float *out, float a, float b, float c, float d) {
	float depth = d - c;

	if (fabs((double)depth) < 0.009999999776482582)
		return kInvalidArgument;

	float halfAngle = a * 0.5f;
	double sine = sin((double)halfAngle);

	if (fabs(sine) < 0.009999999776482582)
		return kInvalidArgument;

	memset(out, 0, 16 * sizeof(float));
	out[11] = 1.0f;

	float scaleZ = d / depth;

	out[10] = scaleZ;

	float cotangent = (float)(cos((double)halfAngle) / sine);

	out[0] = cotangent * b;
	out[5] = cotangent;
	out[14] = -(scaleZ * c);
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
	x = newX;
	y = newY;
	z = newZ;
	return &x;
}

double lengthSquared(float *vector) {
	return vector[0] * vector[0] + vector[1] * vector[1] + vector[2] * vector[2];
}

double dot3(float *a, float *b) {
	return a[2] * b[2] + a[1] * b[1] + a[0] * b[0];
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

	snprintf(buffer, kToStringCapacity, "Q:(%.3f,%.3f,%.3f, %.3f)", (double)x, (double)y, (double)z, (double)w);
	return buffer;
}

float *Quaternion::setAxisAngle(float *axis, float angle) {
	float half = angle * 0.5f;
	float sine = (float)sin((double)half);

	w = (float)cos((double)half);
	x = sine * axis[0];
	y = sine * axis[1];
	z = sine * axis[2];
	return axis;
}

double Quaternion::length() {
	return (float)sqrt((double)(x * x + y * y + z * z + w * w));
}

void Quaternion::scale(float factor) {
	w = factor * w;
	x = factor * x;
	y = factor * y;
	z = factor * z;
}

void Quaternion::normalize() {
	float inverse = 1.0f / (float)length();

	scale(inverse);
}

void Quaternion::assignSum(float *a, float *b) {
	w = a[3] + b[3];
	x = a[0] + b[0];
	y = a[1] + b[1];
	z = a[2] + b[2];
}

void Quaternion::assignDifference(float *a, float *b) {
	w = a[3] - b[3];
	x = a[0] - b[0];
	y = a[1] - b[1];
	z = a[2] - b[2];
}

void Quaternion::addAssign(float *other) {
	w = other[3] + w;
	x = other[0] + x;
	y = other[1] + y;
	z = other[2] + z;
}

void Quaternion::subtractAssign(float *other) {
	w = w - other[3];
	x = x - other[0];
	y = y - other[1];
	z = z - other[2];
}

int Quaternion::multiply(float *a, float *b) {
	Quaternion result;

	result.w = b[3] * a[3] - a[0] * b[0] - b[1] * a[1] - b[2] * a[2];
	result.x = a[0] * b[3] + b[0] * a[3] + b[2] * a[1] - b[1] * a[2];
	result.y = a[1] * b[3] + a[2] * b[0] + b[1] * a[3] - b[2] * a[0];
	result.z = a[2] * b[3] + b[2] * a[3] + b[1] * a[0] - a[1] * b[0];
	*this = result;
	return floatBits(result.z);
}

int Quaternion::divide(float *a, float *b) {
	Quaternion conjugate;
	Quaternion numerator;
	Quaternion denominator;

	conjugate.x = -b[0];
	conjugate.y = -b[1];
	conjugate.z = -b[2];
	conjugate.w = b[3];
	numerator.multiply(a, &conjugate.x);

	int result = denominator.multiply(&conjugate.x, &conjugate.x);

	w = numerator.w / denominator.w;
	x = numerator.x / denominator.w;
	y = numerator.y / denominator.w;
	z = numerator.z / denominator.w;
	return result;
}

void Quaternion::squareAssign() {
	float doubled = w + w;

	w = w * w - x * x - y * y - z * z;
	x = doubled * x;
	y = doubled * y;
	z = doubled * z;
}

void Quaternion::applyHalfAngleMapping() {
	float planar = (float)sqrt((double)(x * x + y * y + w * w));
	float inverse;

	if (planar == 0.0f)
		inverse = 1.0f;
	else
		inverse = 1.0f / planar;

	float scaledW = inverse * w;
	float scaledX = inverse * x;
	float scaledZ = inverse * z;
	float ratio = 1.0f / (float)sqrt((double)(scaledX * scaledX + scaledW * scaledW));
	float lower = (float)sqrt((double)((1.0f - scaledZ) * 0.5f));
	float root = (float)sqrt((double)inverse);
	float factor = lower * ratio * root;

	w = scaledW * factor;
	x = scaledX * factor;
	y = (float)sqrt((double)((scaledZ + 1.0f) * 0.5f)) * root;
}

double Quaternion::cosAngle(float *other) {
	Quaternion *otherQuaternion = (Quaternion *)other;
	float otherLength = (float)otherQuaternion->length();
	float inverseLength = 1.0f / ((float)length() * otherLength);
	float dotProduct = other[3] * w + other[2] * z + other[1] * y + other[0] * x;

	return inverseLength * dotProduct;
}

double Quaternion::dot(float *other) {
	return other[3] * w + other[2] * z + other[1] * y + other[0] * x;
}

void Quaternion::setLength(float newLength) {
	float current = (float)length();

	if (current == 0.0f) {
		z = 0.0f;
		y = 0.0f;
		x = 0.0f;
		w = 1.0f;
	} else {
		float factor = newLength / current;

		scale(factor);
	}
}

int Quaternion::equals(float *other) {
	return w == other[3] && x == other[0] && y == other[1] && z == other[2];
}

void Quaternion::invert() {
	float squared = x * x + y * y + z * z + w * w;
	float inverse;

	if (squared == 1.0f)
		inverse = 1.0f;
	else
		inverse = 1.0f / squared;

	w = inverse * w;
	x = -(inverse * x);
	y = -(inverse * y);
	z = -(inverse * z);
}

int Quaternion::conjugateNormalized() {
	normalize();
	x = -x;
	y = -y;
	z = -z;
	return 0;
}

void Quaternion::exp() {
	float vectorLength = (float)sqrt((double)(x * x + y * y + z * z));
	float factor;

	if (vectorLength <= 0.0f)
		factor = 1.0f;
	else
		factor = (float)(sin((double)vectorLength) / vectorLength);

	w = (float)cos((double)vectorLength);
	x = factor * x;
	y = factor * y;
	z = factor * z;
}

void Quaternion::log() {
	double angle;

	if (w == 0.0f) {
		angle = (double)1.5707964f;
	} else {
		float quotient = (float)sqrt((double)(x * x + y * y + z * z)) / w;

		angle = atan2((double)quotient, 1.0);
	}

	w = 0.0f;
	x = (float)(angle * x);
	y = (float)(angle * y);
	z = (float)(angle * z);
}

void Quaternion::logDifference(float *a, float *b) {
	Quaternion difference;
	Quaternion inverse;

	inverse.x = a[0];
	inverse.y = a[1];
	inverse.z = a[2];
	inverse.w = a[3];
	inverse.invert();
	difference.multiply(&inverse.x, b);

	float vectorLength = (float)sqrt((double)(difference.z * difference.z + difference.y * difference.y + difference.x * difference.x));
	float cosine = (float)((Quaternion *)a)->cosAngle(b);
	double angle;

	if (cosine == 0.0f)
		angle = (double)1.5707964f;
	else
		angle = atan2((double)(vectorLength / cosine), 1.0);

	if (vectorLength != 0.0f)
		angle = (double)(float)(angle / vectorLength);

	w = 0.0f;
	x = (float)(angle * difference.x);
	y = (float)(angle * difference.y);
	z = (float)(angle * difference.z);
}

void Quaternion::slerp(float *a, float *b, float spinTurns, float amount) {
	float weightA;
	float weightB;
	float cosine = (float)((Quaternion *)a)->dot(b);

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

	x = weightA * a[0] + weightB * b[0];
	y = weightB * b[1] + weightA * a[1];
	z = weightB * b[2] + weightA * a[2];
	w = weightB * b[3] + weightA * a[3];
}

float *Quaternion::toMatrix(float *matrix) {
	float x2 = x + x;
	float y2 = y + y;
	float z2 = z + z;
	float wx = x2 * w;
	float wy = y2 * w;
	float wz = z2 * w;
	float xx = x2 * x;
	float xy = y2 * x;
	float xz = z2 * x;
	float yy = y2 * y;
	float yz = z2 * y;
	float zz = z2 * z;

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

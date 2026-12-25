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
#include "common/util.h"

#include "zerocomico/anim_set.h"
#include "zerocomico/audio_film.h"
#include "zerocomico/e3d/api.h"
#include "zerocomico/lucifer.h"
#include "zerocomico/text_stream.h"
#include "zerocomico/token_reader.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

namespace {

const int kEntityKindCamera = 1;
const int kEntityKindLight = 2;
const int kEntityKindMesh = 3;
const int kEntityKindTarget = 4;

const uint32 kMeshFlagSkinBone = 0x20000;

} // End of anonymous namespace

bool WordReader::readWord(Common::SeekableReadStream *stream, char *buffer, int32 capacity) {
	int32 length = 0;
	int value = stream->readByte();

	while (!stream->eos() && (value == ' ' || value == '\t' || value == '\r' || value == '\n')) {
		value = stream->readByte();
	}

	while (!stream->eos() && value != ' ' && value != '\t' && value != '\r' && value != '\n') {
		if (length < capacity - 1) {
			buffer[length++] = (char)value;
		}

		value = stream->readByte();
	}

	buffer[length] = 0;

	return length > 0;
}

bool WordReader::readInt(Common::SeekableReadStream *stream, int *value) {
	char word[64];

	if (!readWord(stream, word, sizeof(word))) {
		return false;
	}

	*value = (int)strtol(word, nullptr, 10);

	return true;
}

bool WordReader::readDouble(Common::SeekableReadStream *stream, double *value) {
	char word[64];

	if (!readWord(stream, word, sizeof(word))) {
		return false;
	}

	*value = strtod(word, nullptr);

	return true;
}

Point2::Point2(double newX, double newY) {
	x = newX;
	y = newY;
}

Point2::Point2() {
	x = 0.0;
	y = 0.0;
}

Segment2::Segment2(Point2 *first, Point2 *second) {
	start.x = first->x;
	start.y = first->y;
	end = *second;
	normal.x = 0.0;
	normal.y = 0.0;
}

Segment2::Segment2(Segment2 *other) {
	*this = *other;
}

Segment2::Segment2() {
	normal.x = 0.0;
	normal.y = 0.0;
}

void Segment2::computeNormal() {
	normal.x = (float)(end.y - start.y);
	normal.y = (float)(start.x - end.x);

	float normalXSquared = (float)(normal.x * normal.x);
	float normalYSquared = (float)(normal.y * normal.y);
	double magnitude = sqrtf(normalXSquared + normalYSquared);

	if (magnitude != 0.0) {
		double scaleFactor = (float)(1000.0 / magnitude);

		normal.x = (float)(scaleFactor * normal.x);
		normal.y = (float)(scaleFactor * normal.y);
	}
}

Point2 *Segment2::pointAt(Point2 *result, double parameter) {
	float offsetY = (float)(end.y - start.y);
	float scaledY = (float)(offsetY * parameter);
	float offsetX = (float)(end.x - start.x);
	float scaledX = (float)(offsetX * parameter);
	Point2 point((float)(scaledX + start.x), (float)(scaledY + start.y));

	*result = point;

	return result;
}

double Segment2::length() {
	double deltaX = (float)(end.x - start.x);
	double deltaY = (float)(end.y - start.y);
	float squaredX = (float)(deltaX * deltaX);
	float squaredY = (float)(deltaY * deltaY);

	return sqrtf(squaredX + squaredY);
}

double Segment2::intersectParam(Segment2 *other, int *parallelFree, int *ahead, double epsilon) {
	double lengthX = (float)(end.x - start.x);
	double lengthY = (float)(end.y - start.y);
	double deltaX = (float)(start.x - other->start.x);
	double deltaY = (float)(start.y - other->start.y);
	float lengthXDot = (float)(lengthX * other->normal.x);
	float lengthYDot = (float)(lengthY * other->normal.y);
	double denominator = -(float)(lengthXDot + lengthYDot);

	*parallelFree = fabs(denominator) > epsilon;

	float deltaXDot = (float)(deltaX * other->normal.x);
	float deltaYDot = (float)(deltaY * other->normal.y);
	double numerator = (float)(deltaXDot + deltaYDot);

	if (ahead) {
		*ahead = numerator > epsilon;
	}

	if (*parallelFree) {
		return (float)(numerator / denominator);
	}

	return 0.0;
}

bool Segment2::isFront(Point2 *point, double epsilon) {
	return classifyPoint(point, epsilon) == 1;
}

int Segment2::classifyPoint(Point2 *point, double epsilon) {
	double offsetX = (float)(point->x - start.x);
	double offsetY = (float)(point->y - start.y);
	float distanceX = (float)(offsetX * normal.x);
	float distanceY = (float)(offsetY * normal.y);
	double distance = (float)(distanceX + distanceY);

	if (distance > epsilon) {
		return 1;
	}

	if (-epsilon <= distance) {
		return 2;
	}

	return 0;
}

int Segment2::classifySegment(Segment2 *other, double epsilon) {
	int first = classifyPoint(&other->start, epsilon);
	int second = classifyPoint(&other->end, epsilon);

	if (first == second) {
		switch (first) {
		case 0:
			return 0;

		case 1:
			return 1;

		case 2:
			return 3;
		}
	}

	if (first != 2 && second != 2) {
		return 2;
	}

	int side;

	if (first == 2) {
		side = second;
	} else {
		side = first;
	}

	if (!side) {
		return 0;
	}

	if (side == 1) {
		return 1;
	}

	return 2;
}

int Polygon2::readText(Common::SeekableReadStream *stream, Polygon2 *polygon) {
	char word[256];
	int32 count = 0;

	polygon->clear();

	if (!WordReader::readWord(stream, word, sizeof(word))) {
		return 1;
	}

	if (strcmp(word, "poly") != 0) {
		return 1;
	}

	if (WordReader::readWord(stream, word, sizeof(word))) {
		count = (int32)strtol(word, nullptr, 10);
	}

	for (int32 i = 0; i < count; i++) {
		Point2 point;

		if (WordReader::readWord(stream, word, sizeof(word))) {
			point.x = strtod(word, nullptr);
		}

		if (WordReader::readWord(stream, word, sizeof(word))) {
			point.y = strtod(word, nullptr);
		}

		polygon->push_back(point);
	}

	return 0;
}

Vec3::Vec3() {
	x = 0.0f;
	y = 0.0f;
	z = 0.0f;
}

Vec3::Vec3(float newX, float newY, float newZ) {
	x = newX;
	y = newY;
	z = newZ;
}

Vec3 *Vec3::normalize(Vec3 *result, const Vec3 *v) {
	float magnitude = (float)length(v);
	Vec3 zero(0.0f, 0.0f, 0.0f);

	if (magnitude == 0.0f) {
		*result = zero;
	} else {
		float k = 1.0f / magnitude;
		Vec3 scaled;

		scale(&scaled, v, k);
		*result = scaled;
	}

	return result;
}

Vec3 *Vec3::scale(Vec3 *result, const Vec3 *v, float k) {
	float newZ = k * v->z;
	float newY = k * v->y;
	float newX = k * v->x;

	*result = Vec3(newX, newY, newZ);

	return result;
}

double Vec3::length(const Vec3 *v) {
	float squared = lengthSquared(v);

	if (squared == 0.0f) {
		return 0.0;
	}

	return sqrtf(squared);
}

float Vec3::lengthSquared(const Vec3 *v) {
	return v->x * v->x + v->y * v->y + v->z * v->z;
}

float Vec3::dot(const Vec3 *a, const Vec3 *b) {
	return a->x * b->x + a->y * b->y + a->z * b->z;
}

Vec3 *Vec3::subtract(Vec3 *result, const Vec3 *a, const Vec3 *b) {
	float newZ = a->z - b->z;
	float newY = a->y - b->y;
	float newX = a->x - b->x;

	*result = Vec3(newX, newY, newZ);

	return result;
}

Vec3 *Vec3::scale(Vec3 *result, float k, const Vec3 *v) {
	float newZ = k * v->z;
	float newY = k * v->y;
	float newX = k * v->x;

	*result = Vec3(newX, newY, newZ);

	return result;
}

char *Vec3::toString() {
	char *buffer = g_engine->vec3TextBuffer;

	snprintf(buffer, sizeof(g_engine->vec3TextBuffer), "%.4f,%.4f,%.4f", (double)x, (double)y, (double)z);

	return buffer;
}

Vec3 *Vec3::addAssign(Vec3 *other) {
	x = x + other->x;
	y = y + other->y;
	z = z + other->z;

	return this;
}

Vec3 *Vec3::add(Vec3 *result, Vec3 *a, Vec3 *b) {
	float newZ = a->z + b->z;
	float newY = a->y + b->y;
	float newX = a->x + b->x;

	*result = Vec3(newX, newY, newZ);

	return result;
}

Vec3 *Vec3::cross(Vec3 *result, Vec3 *a, Vec3 *b) {
	float newZ = a->x * b->y - a->y * b->x;
	float newY = a->z * b->x - a->x * b->z;
	float newX = a->y * b->z - a->z * b->y;

	*result = Vec3(newX, newY, newZ);

	return result;
}

float Vec3::distance(Vec3 *b, Vec3 *a) {
	Vec3 difference;

	subtract(&difference, a, b);

	return (float)length(&difference);
}

Vec3 *Vec3::divideAssign(float k) {
	x = x / k;
	y = y / k;
	z = z / k;

	return this;
}

int Vec3::equals(float *other) {
	return other[0] == x && other[1] == y && other[2] == z;
}

float *Vec3::multiplyComponents(float *factors) {
	x = x * factors[0];
	y = y * factors[1];
	z = z * factors[2];

	return &x;
}

float *Vec3::divide(float *result, const float *source, float divisor) {
	float newZ = source[2] / divisor;
	float newY = source[1] / divisor;
	float newX = source[0] / divisor;

	*reinterpret_cast<Vec3 *>(result) = Vec3(newX, newY, newZ);

	return result;
}

double Vec3::length() {
	float squared = x * x + y * y + z * z;

	if (squared == 0.0f) {
		return 0.0;
	}

	return sqrtf(squared);
}

float *Vec3::subtract(Vec3 *result, Vec3 *other) {
	float newX = x - other->x;
	float newY = y - other->y;
	float newZ = z - other->z;

	result->x = newX;
	result->y = newY;
	result->z = newZ;

	return &result->x;
}

float *Vec3::transform(Vec3 *result, Matrix3 *matrix) {
	float newX = matrix->m[2] * z + matrix->m[1] * y + matrix->m[0] * x;
	float newY = matrix->m[5] * z + matrix->m[3] * x + matrix->m[4] * y;
	float newZ = matrix->m[8] * z + matrix->m[6] * x + matrix->m[7] * y;

	result->x = newX;
	result->y = newY;
	result->z = newZ;

	return &result->x;
}

float *Vec3::cross(Vec3 *result, Vec3 *other) {
	float newX = y * other->z - z * other->y;
	float newY = z * other->x - x * other->z;
	float newZ = x * other->y - y * other->x;

	result->x = newX;
	result->y = newY;
	result->z = newZ;

	return &result->x;
}

double Vec3::dot(Vec3 *other) {
	return other->z * z + other->y * y + other->x * x;
}

float *Vec3::normalizeSnapped(Vec3 *result) {
	float squared = x * x + y * y + z * z;
	float inverse;

	if (squared == 0.0f) {
		inverse = 0.0f;
	} else {
		inverse = sqrtf(squared);

		if (inverse > 0.0f) {
			inverse = 1.0f / inverse;
		}
	}

	float newX = inverse * x;
	float newY = inverse * y;
	float newZ = inverse * z;

	if (fabs(newX) == 1.0) {
		newZ = 0.0f;
		newY = 0.0f;
	}

	if (fabs(newY) == 1.0) {
		newZ = 0.0f;
		newX = 0.0f;
	}

	if (fabs(newZ) == 1.0) {
		newY = 0.0f;
		newX = 0.0f;
	}

	result->x = newX;
	result->y = newY;
	result->z = newZ;

	return &result->x;
}

float *Vec3::transformByRows(Matrix3 *matrix, Vec3 *result) {
	result->x = matrix->m[2] * z + matrix->m[1] * y + matrix->m[0] * x;
	result->y = matrix->m[5] * z + matrix->m[3] * x + matrix->m[4] * y;
	result->z = matrix->m[8] * z + matrix->m[6] * x + matrix->m[7] * y;

	return matrix->m;
}

Vec3 *Matrix3::transform(Vec3 *result, const Vec3 *source) {
	Vec3 transformed;

	transformed.x = Vec3::dot(source, reinterpret_cast<const Vec3 *>(&m[0]));
	transformed.y = Vec3::dot(source, reinterpret_cast<const Vec3 *>(&m[3]));
	transformed.z = Vec3::dot(source, reinterpret_cast<const Vec3 *>(&m[6]));
	*result = transformed;

	return result;
}

int Matrix3::fromEuler(float angleA, float angleB, float angleC) {
	double sinA = sin((double)angleA);
	float cosA = (float)cos((double)angleA);
	double sinB = sin((double)angleB);
	float cosB = (float)cos((double)angleB);
	double sinC = sin((double)angleC);
	float cosC = (float)cos((double)angleC);
	float sinCsinB = (float)(sinC * sinB);
	float sinCcosB = (float)(sinC * cosB);
	float cosCcosB = cosC * cosB;

	m[0] = (float)((float)(sinCsinB * sinA) + cosCcosB);
	m[1] = (float)((float)((float)(sinB * sinA) * cosC) - sinCcosB);
	m[2] = (float)(sinB * cosA);
	m[3] = (float)(sinC * cosA);
	m[4] = (float)(cosC * cosA);
	m[5] = (float)-sinA;
	m[6] = (float)((float)(sinCcosB * sinA) - (float)(cosC * sinB));
	m[7] = (float)((float)(cosCcosB * sinA) + sinCsinB);
	m[8] = cosB * cosA;

	return 0;
}

int Matrix3::multiply(Matrix3 *a, Matrix3 *b) {
	float product[9];

	product[0] = a->m[0] * b->m[0] + a->m[1] * b->m[3] + b->m[6] * a->m[2];
	product[1] = a->m[1] * b->m[4] + b->m[7] * a->m[2] + b->m[1] * a->m[0];
	product[2] = b->m[8] * a->m[2] + a->m[1] * b->m[5] + b->m[2] * a->m[0];
	product[3] = a->m[3] * b->m[0] + b->m[6] * a->m[5] + a->m[4] * b->m[3];
	product[4] = b->m[7] * a->m[5] + b->m[4] * a->m[4] + b->m[1] * a->m[3];
	product[5] = b->m[8] * a->m[5] + b->m[5] * a->m[4] + b->m[2] * a->m[3];
	product[6] = a->m[7] * b->m[3] + a->m[8] * b->m[6] + b->m[0] * a->m[6];
	product[7] = a->m[8] * b->m[7] + a->m[7] * b->m[4] + b->m[1] * a->m[6];
	product[8] = b->m[2] * a->m[6] + a->m[8] * b->m[8] + a->m[7] * b->m[5];
	memcpy(m, product, sizeof(m));

	return 0;
}

int Matrix3::setDiagonal(float a, float b, float c) {
	memset(m, 0, sizeof(m));
	m[0] = a;
	m[4] = b;
	m[8] = c;

	return 0;
}

int Matrix3::transposeFrom(Matrix3 *source) {
	float copy[9];

	memcpy(copy, source->m, sizeof(copy));
	m[0] = copy[0];
	m[4] = copy[4];
	m[8] = copy[8];
	m[1] = copy[3];
	m[3] = copy[1];
	m[2] = copy[6];
	m[6] = copy[2];
	m[5] = copy[7];
	m[7] = copy[5];

	return 0;
}

void *Matrix3::getIdentity(void *destination) {
	Vec3 scratch;
	float *rowResult = reinterpret_cast<Vec3 *>(&m[0])->normalizeSnapped(&scratch);
	float *output = static_cast<float *>(destination);

	output[0] = rowResult[0];
	output[1] = rowResult[1];
	output[2] = rowResult[2];
	rowResult = reinterpret_cast<Vec3 *>(&m[3])->normalizeSnapped(&scratch);
	output[3] = rowResult[0];
	output[4] = rowResult[1];
	output[5] = rowResult[2];
	rowResult = reinterpret_cast<Vec3 *>(&m[6])->normalizeSnapped(&scratch);
	output[6] = rowResult[0];
	output[7] = rowResult[1];
	output[8] = rowResult[2];

	return rowResult;
}

float *Matrix3::multiplyTo(Matrix3 *destination, Matrix3 *other) {
	float product[9];

	product[0] = other->m[3] * m[1] + other->m[0] * m[0] + m[2] * other->m[6];
	product[1] = other->m[4] * m[1] + other->m[7] * m[2] + other->m[1] * m[0];
	product[2] = other->m[8] * m[2] + other->m[2] * m[0] + other->m[5] * m[1];
	product[3] = other->m[3] * m[4] + m[3] * other->m[0] + other->m[6] * m[5];
	product[4] = other->m[7] * m[5] + other->m[4] * m[4] + other->m[1] * m[3];
	product[5] = other->m[8] * m[5] + other->m[5] * m[4] + other->m[2] * m[3];
	product[6] = m[8] * other->m[6] + m[7] * other->m[3] + other->m[0] * m[6];
	product[7] = m[8] * other->m[7] + m[7] * other->m[4] + other->m[1] * m[6];
	product[8] = other->m[2] * m[6] + m[8] * other->m[8] + m[7] * other->m[5];
	memcpy(destination->m, product, sizeof(destination->m));

	return destination->m;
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

int Matrix3::fromEulerXYZ(float angleA, float angleB, float angleC) {
	double sinA = sin((double)angleA);
	float cosA = (float)cos((double)angleA);
	double sinB = sin((double)angleB);
	float cosB = (float)cos((double)angleB);
	double sinC = sin((double)angleC);
	float cosC = (float)cos((double)angleC);
	float sinCsinB = (float)(sinC * sinB);
	float sinCcosB = (float)(sinC * cosB);
	float cosCcosB = cosC * cosB;

	m[0] = (float)((float)(sinCsinB * sinA) + cosCcosB);
	m[1] = (float)((float)((float)(sinB * sinA) * cosC) - sinCcosB);
	m[2] = (float)(sinB * cosA);
	m[3] = (float)(sinC * cosA);
	m[4] = (float)(cosC * cosA);
	m[5] = (float)-sinA;
	m[6] = (float)((float)(sinCcosB * sinA) - (float)(cosC * sinB));
	m[7] = (float)((float)(cosCcosB * sinA) + sinCsinB);
	m[8] = cosB * cosA;

	return 0;
}

int Matrix3::fromAxisAngleRodrigues(float axisX, float axisY, float axisZ, float angle) {
	double sine = sin((double)angle);
	float cosine = (float)cos((double)angle);
	float squareX = axisX * axisX;
	float squareY = axisY * axisY;
	float squareZ = axisZ * axisZ;
	float oneMinusCosine = 1.0f - cosine;
	float scaledX = oneMinusCosine * axisX;
	float scaledXY = scaledX * axisY;
	float scaledYZ = oneMinusCosine * axisY * axisZ;
	float scaledXZ = scaledX * axisZ;
	float sineX = (float)(sine * axisX);
	float sineY = (float)(sine * axisY);
	float sineZ = (float)(sine * axisZ);

	m[0] = squareX + cosine - squareX * cosine;
	m[1] = sineZ + scaledXY;
	m[2] = scaledXZ - sineY;
	m[3] = scaledXY - sineZ;
	m[4] = squareY + cosine - squareY * cosine;
	m[5] = sineX + scaledYZ;
	m[6] = sineY + scaledXZ;
	m[7] = scaledYZ - sineX;
	m[8] = squareZ + cosine - squareZ * cosine;

	return 0;
}

Entity::Entity(E3d::Body *body, EntitySet *set) {
	flags = 0;
	kind = 0;
	frameCallbackData = nullptr;
	lookAtFlagMask = 0;
	unk30 = 0;
	unk38 = 0;
	unk3C = 0;
	unk40 = 0;
	unk44 = 0;
	entitySet = set;
	frameCallbackStart = nullptr;
	frameCallbackStep = nullptr;
	frameCallbackEnd = nullptr;
	lookAt = nullptr;
	animTable = nullptr;
	film = nullptr;
	saveIndex = 0;
	unk20 = 0;
	dllObject = nullptr;
	firstChild = nullptr;

	if (!body) {
		return;
	}

	dllObject = body;
	body->unk0038 = 0;
	firstChild = static_cast<E3d::BodyPart *>(dllObject->parts.head);

	if (!firstChild) {
		warning("Entity::Entity(): body '%s' has no part", body->name);

		return;
	}

	int tag = firstChild->kindTag;

	if (tag == E3d::kTagCamera) {
		kind = kEntityKindCamera;

		return;
	}

	if (tag == E3d::kTagLight) {
		kind = kEntityKindLight;

		return;
	}

	if (tag == E3d::kTagMesh || tag == E3d::kTagDummyPart) {
		kind = kEntityKindMesh;

		if (firstChild->object && (static_cast<E3d::Mesh *>(firstChild->object)->flags & 0x10000) != 0) {
			flags |= 0x40;
		}

		if (tag == E3d::kTagDummyPart) {
			flags |= 0x80;
		}

		return;
	}

	if (tag == E3d::kTagTargetPart) {
		kind = kEntityKindTarget;
	}
}

void Entity::setPropertyXY(int mode, float x, float y) {
	setVectorRaw(x, y, 0.0f, mode);
}

void Entity::getPositionInto(int mode, Vec3 *out) {
	getVector(out, mode);
}

void Entity::setPositionFlagFirst(int mode, float x, float y, float z) {
	setVectorRaw(x, y, z, mode);
}

void Entity::release() {
	if (animTable && (flags & 0x200) != 0) {
		delete[] animTable;
		animTable = nullptr;
	}

	if (lookAt) {
		delete lookAt;
		lookAt = nullptr;
	}
}

char *Entity::getName() {
	return dllObject->name;
}

void Entity::getVector(Vec3 *out, int mode) {
	if (kind == kEntityKindCamera) {
		E3d::Camera *camera = static_cast<E3d::Camera *>(firstChild->object);

		switch (mode) {
		case 0:
			out->x = camera->source.x;
			out->y = camera->source.y;
			out->z = camera->source.z;
			break;

		case 1:
			out->x = camera->target.x;
			out->y = camera->target.y;
			out->z = camera->target.z;
			break;

		case 5:
			out->x = camera->fogStart;
			out->z = 0.0f;
			out->y = camera->fogEnd;
			break;

		case 7:
			out->x = camera->fov;
			out->y = 0.0f;
			out->z = 0.0f;
			break;

		case 9:
			out->x = camera->fogColor.r;
			out->y = camera->fogColor.g;
			out->z = camera->fogColor.b;
			break;

		default:
			break;
		}
	} else if (kind == kEntityKindLight) {
		E3d::Light *light = static_cast<E3d::Light *>(firstChild->object);

		if (mode) {
			out->x = light->view.target.x;
			out->y = light->view.target.y;
			out->z = light->view.target.z;
		} else {
			out->x = light->view.source.x;
			out->y = light->view.source.y;
			out->z = light->view.source.z;
		}

		switch (mode) {
		case 0:
			out->x = light->view.source.x;
			out->y = light->view.source.y;
			out->z = light->view.source.z;
			break;

		case 1:
			out->x = light->view.target.x;
			out->y = light->view.target.y;
			out->z = light->view.target.z;
			break;

		case 2:
			out->x = light->color.r;
			out->y = light->color.g;
			out->z = light->color.b;
			break;

		case 3:
		case 7:
			out->y = 0.0f;
			out->x = light->falloff;
			out->z = 0.0f;
			break;

		case 4:
			out->y = 0.0f;
			out->x = light->hotspot;
			out->z = 0.0f;
			break;

		case 5:
			out->z = 0.0f;
			out->x = light->nearRange;
			out->y = light->farRange;
			break;

		case 6:
			if (light->litmapMaterial) {
				out->x = light->litmapMaterial->diffuse.r;
				out->y = light->litmapMaterial->diffuse.g;
				out->z = light->litmapMaterial->diffuse.b;
			}

			break;

		default:
			break;
		}
	} else if (kind == kEntityKindMesh) {
		if (mode == 0) {
			if ((dllObject->flags & 0x10) != 0) {
				out->x = dllObject->position.x;
				out->y = dllObject->position.y;
				out->z = dllObject->position.z;
			} else if (firstChild->positionPointer) {
				out->x = firstChild->positionPointer[0];
				out->y = firstChild->positionPointer[1];
				out->z = firstChild->positionPointer[2];
			} else {
				warning("Entity::getVector(): part '%s' has no position", firstChild->name);
			}
		} else if (mode == 8) {
			E3d::Mesh *mesh = static_cast<E3d::Mesh *>(firstChild->object);

			out->x = mesh->scaledCenter.x;
			out->y = mesh->scaledCenter.y;
			out->z = mesh->scaledCenter.z;
		}
	}
}

int Entity::setBodyParams(int what, float x0, float y0, float x1, float y1, int unused5, int unused6, int unused7) {
	if (kind == kEntityKindMesh) {
		E3d::Mesh *mesh = static_cast<E3d::Mesh *>(firstChild->object);

		if (what == 10) {
			E3d::MeshSprite *sprite = static_cast<E3d::MeshSprite *>(mesh->attachment);

			if (sprite) {
				sprite->uvRect[0] = x0;
				sprite->uvRect[1] = y0;
				sprite->uvRect[2] = x1;
				sprite->uvRect[3] = y1;
			}
		}
	}

	return 0;
}

void Entity::setVectorRaw(float x, float y, float z, int mode) {
	if (kind == kEntityKindCamera) {
		E3d::Camera *camera = static_cast<E3d::Camera *>(firstChild->object);

		switch (mode) {
		case 0:
			camera->source.x = x;
			camera->source.y = y;
			camera->source.z = z;
			break;

		case 1:
			camera->target.x = x;
			camera->target.y = y;
			camera->target.z = z;
			break;

		case 5:
			camera->fogStart = x;
			camera->fogEnd = y;
			break;

		case 7:
			camera->fov = x;
			break;

		case 9:
			camera->fogColor.r = x;
			camera->fogColor.g = y;
			camera->fogColor.b = z;
			break;

		default:
			break;
		}
	} else if (kind == kEntityKindLight) {
		E3d::Light *light = static_cast<E3d::Light *>(firstChild->object);

		switch (mode) {
		case 0:
			light->view.source.x = x;
			light->view.source.y = y;
			light->view.source.z = z;
			break;

		case 1:
			light->view.target.x = x;
			light->view.target.y = y;
			light->view.target.z = z;
			break;

		case 2:
			light->color.r = x;
			light->color.g = y;
			light->color.b = z;
			break;

		case 3:
			light->falloff = x;
			break;

		case 4:
			light->hotspot = x;
			break;

		case 5:
			light->nearRange = x;
			light->farRange = y;
			break;

		case 6:
			if (light->litmapMaterial) {
				light->litmapMaterial->diffuse.r = x;
				light->litmapMaterial->diffuse.g = y;
				light->litmapMaterial->diffuse.b = z;
			}

			break;

		default:
			break;
		}
	} else if (kind == kEntityKindMesh) {
		dllObject->position.x = x;
		dllObject->position.y = y;
		dllObject->position.z = z;
	}
}

void Entity::setVector(Vec3 *vector, int mode) {
	setVectorRaw(vector->x, vector->y, vector->z, mode);
}

void Entity::setScaledVector(Vec3 *vector) {
	float factor = dllObject->scale.x;
	float newZ = factor * vector->z;
	float newY = factor * vector->y;
	float newX = factor * vector->x;

	setVectorRaw(newX, newY, newZ, 0);
}

void Entity::rotate(int mode, float x, float y, float z, float angle) {
	Matrix3 *rotation = reinterpret_cast<Matrix3 *>(&dllObject->rotation);
	Matrix3 incremental;
	Matrix3 product;

	switch (mode) {
	case 0:
		incremental.fromAxisAngleRodrigues(x, y, z, angle);
		rotation->multiplyTo(&product, &incremental);
		memcpy(rotation->m, product.m, sizeof(rotation->m));
		break;

	case 1:
		rotation->fromAxisAngleRodrigues(x, y, z, angle);
		break;

	case 2:
		incremental.fromEulerXYZ(x, y, z);
		rotation->multiplyTo(&product, &incremental);
		memcpy(rotation->m, product.m, sizeof(rotation->m));
		break;

	case 3:
		rotation->fromEulerXYZ(x, y, z);
		break;

	default:
		break;
	}
}

void Entity::setMatrix(int mode, Matrix3 *matrix) {
	Matrix3 *rotation = reinterpret_cast<Matrix3 *>(&dllObject->rotation);
	Matrix3 product;

	switch (mode) {
	case 0:
	case 2:
		rotation->multiplyTo(&product, matrix);
		memcpy(rotation->m, product.m, sizeof(rotation->m));
		break;

	case 1:
	case 3:
		memcpy(rotation->m, matrix->m, sizeof(rotation->m));
		break;

	default:
		break;
	}
}

void Entity::rotateByVector(int mode, Vec3 *axis, float angle) {
	rotate(mode, axis->x, axis->y, axis->z, angle);
}

void Entity::getForwardVector(Vec3 *out) {
	Vec3 forward(0.0f, 0.0f, -1.0f);
	Vec3 transformed;

	forward.transform(&transformed, reinterpret_cast<Matrix3 *>(firstChild->matrixPointer));
	out->x = transformed.x;
	out->y = transformed.y;
	out->z = transformed.z;
}

void Entity::getMatrix(Matrix3 *out) {
	if ((dllObject->flags & 0x10) != 0) {
		memcpy(out->m, dllObject->rotation.m, sizeof(out->m));
	} else {
		float identity[9];

		reinterpret_cast<Matrix3 *>(firstChild->matrixPointer)->getIdentity(identity);
		memcpy(out->m, identity, sizeof(out->m));
	}
}

void Entity::getChildVector(const char *childName, Vec3 *out) {
	E3d::ObjectNode *node = dllObject->parts.head;

	if (!node) {
		return;
	}

	while (scumm_stricmp(childName, node->name) != 0) {
		node = node->nextLink;

		if (!node) {
			return;
		}
	}

	E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

	if (part->positionPointer) {
		out->x = part->positionPointer[0];
		out->y = part->positionPointer[1];
		out->z = part->positionPointer[2];
	}
}

int Entity::setChildFlags(const char *childName, int16 which, int enable) {
	E3d::ObjectNode *node = dllObject->parts.head;
	E3d::E3dApi *api = g_engine->lucifer->api;

	if (!node) {
		return 0;
	}

	while (scumm_stricmp(childName, node->name) != 0) {
		node = node->nextLink;

		if (!node) {
			return 0;
		}
	}

	E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

	if ((which & 2) != 0 && part->kindTag == E3d::kTagMesh) {
		E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->object);

		if ((mesh->flags & kMeshFlagSkinBone) != 0) {
			mesh = static_cast<E3d::SkinBone *>(mesh->attachment)->flesh;
		}

		if (enable) {
			api->setMeshFlags(mesh, 1);
		} else {
			api->clearMeshFlags(mesh, 1);
		}
	}

	if ((which & 0x100) != 0 && part->kindTag == E3d::kTagMesh) {
		E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->object);

		if ((mesh->flags & kMeshFlagSkinBone) != 0) {
			mesh = static_cast<E3d::SkinBone *>(mesh->attachment)->flesh;
		}

		if (enable) {
			api->setMeshFlags(mesh, 0x20000000);
		} else {
			api->clearMeshFlags(mesh, 0x20000000);
		}
	}

	if ((which & 4) != 0 && part->kindTag == E3d::kTagMesh) {
		E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->object);

		if ((mesh->flags & kMeshFlagSkinBone) != 0) {
			mesh = static_cast<E3d::SkinBone *>(mesh->attachment)->flesh;
		}

		if (enable) {
			api->setMeshFlags(mesh, 0x10000000);
		} else {
			api->clearMeshFlags(mesh, 0x10000000);
		}
	}

	return 1;
}

int Entity::setPosition(float x, float y, float z, int unused) {
	E3d::E3dApi *api = g_engine->lucifer->api;

	dllObject->scale.x = x;
	dllObject->scale.y = y;
	dllObject->scale.z = z;

	return api->setBodyPosition(dllObject, &dllObject->scale.x);
}

void Entity::getPosition(Vec3 *out) {
	float newX = dllObject->scale.x;
	float newY = dllObject->scale.y;
	float newZ = dllObject->scale.z;

	out->x = newX;
	out->y = newY;
	out->z = newZ;
}

int Entity::getCurrentAnimIndex() {
	if (dllObject->currentAnimation) {
		return dllObject->currentAnimation->index;
	}

	return 0;
}

int Entity::getAnimPosition(int *out) {
	if (out) {
		*out = (int)(int64)dllObject->time;
	}

	return dllObject->currentAnimationIndex;
}

int Entity::playAnimByName(const char *animName, int enable) {
	E3d::E3dApi *api = g_engine->lucifer->api;

	api->playAnimation(dllObject, animName, 0);

	if (enable != 0) {
		api->setFlags(dllObject, 1);

		return 0;
	}

	api->clearFlags(dllObject, 1);

	return 0;
}

int Entity::playAnim(int index, int enable) {
	E3d::E3dApi *api = g_engine->lucifer->api;

	api->playAnimation(dllObject, nullptr, index);

	if (enable != 0) {
		api->setFlags(dllObject, 1);

		return 0;
	}

	api->clearFlags(dllObject, 1);

	return 0;
}

int Entity::getAnimStatus() {
	uint32 bodyFlags = dllObject->flags;

	if ((bodyFlags & 1) != 0) {
		return 4;
	}

	return 2 - ((bodyFlags & 4) != 0);
}

int Entity::setStateFlag(int which, int enable) {
	E3d::E3dApi *api = g_engine->lucifer->api;
	uint32 mask = 0;

	if (which == 1) {
		mask = 4;
	} else if (which == 4) {
		mask = 1;
	} else if (which == 8) {
		mask = 2;
	} else {
		return which - 8;
	}

	if (enable != 0) {
		api->setFlags(dllObject, mask);
	} else {
		api->clearFlags(dllObject, mask);
	}

	return 0;
}

int Entity::findAnimIndex(const char *animName) {
	E3d::Animation *animation = dllObject->animationHead;
	int index = 0;

	if (!animation) {
		return -1;
	}

	while (scumm_stricmp(animName, animation->name) != 0) {
		animation = static_cast<E3d::Animation *>(animation->nextLink);
		index++;

		if (!animation) {
			return -1;
		}
	}

	return index;
}

int Entity::findSequenceIndex(const char *sequenceName) {
	E3d::Sequence *sequence = dllObject->sequenceHead;
	int index = 0;

	if (!sequence) {
		return -1;
	}

	while (scumm_stricmp(sequenceName, sequence->name) != 0) {
		sequence = static_cast<E3d::Sequence *>(sequence->nextLink);
		index++;

		if (!sequence) {
			return -1;
		}
	}

	return index;
}

int Entity::playSequence(int index, float *blend) {
	g_engine->lucifer->api->queueSequence(dllObject, nullptr, index, blend);

	return 1;
}

int Entity::startPathAnim(int index, float *points, int count) {
	return g_engine->lucifer->api->runPathAnimation(dllObject, index, points, count) ? 1 : 0;
}

int Entity::getAnimCount() {
	return dllObject->animationCount;
}

AnimTableEntry *Entity::buildAnimTable(AnimTableEntry *table, const char **names, int count) {
	AnimTableEntry *entries = table;
	int32 animationCount = dllObject->animationCount;

	if (!entries) {
		entries = animTable;
		table = entries;
	}

	if (names) {
		if (!count) {
			int32 namesCount = 0;

			if (*names) {
				const char **cursor = names;

				while (cursor[1]) {
					++cursor;
					++namesCount;
				}

				namesCount++;
			}

			count = namesCount;
			g_engine->debugLog->logError("num anims %d", namesCount);
		}
	} else if (!count) {
		count = animationCount;
	}

	if (count > animationCount) {
		count = animationCount;
	}

	int32 capacity = 0x7FFFFFFF;

	if (!entries) {
		entries = new AnimTableEntry[count + 1];
		capacity = count + 1;

		for (int i = 0; i <= count; i++) {
			entries[i].animation = nullptr;
			entries[i].index = -1;
		}

		table = entries;
		flags |= 0x200;
	}

	AnimTableEntry *entry = entries;

	if (!names) {
		E3d::Animation *animation = dllObject->animationHead;
		int32 index = 0;

		while (animation && index < capacity) {
			entry->animation = animation;
			entry->index = index;
			entry->frameCount = animation->frameCount;
			entry->distance = animation->distance;
			entry->direction.x = animation->direction.x;
			entry->direction.y = animation->direction.y;
			entry->direction.z = animation->direction.z;
			entry->startPosition.x = animation->startPosition.x;
			entry->startPosition.y = animation->startPosition.y;
			entry->startPosition.z = animation->startPosition.z;

			Vec3 forward(0.0f, 0.0f, -1.0f);
			Vec3 transformed(0.0f, 0.0f, 0.0f);

			forward.transformByRows(reinterpret_cast<Matrix3 *>(&animation->startMatrix), &transformed);
			entry->forward = transformed;
			memcpy(entry->startMatrix.m, animation->startMatrix.m, sizeof(entry->startMatrix.m));
			animation = static_cast<E3d::Animation *>(animation->nextLink);
			++entry;
			++index;
		}

		animTable = entries;

		return entries;
	}

	if (count <= 0) {
		animTable = entries;

		return entries;
	}

	for (int32 i = 0; i < count; i++) {
		E3d::Animation *found = dllObject->animationHead;
		int32 foundIndex = 0;

		while (found && scumm_stricmp(names[i], found->name) != 0) {
			found = static_cast<E3d::Animation *>(found->nextLink);
			++foundIndex;
		}

		if (!found) {
			foundIndex = -1;
		}

		entry->index = foundIndex;

		if (foundIndex < 0) {
			g_engine->debugLog->logError("Cant Find %s animation in body %s", names[i], dllObject->name);

			return nullptr;
		}

		E3d::Animation *animation = nullptr;
		int32 total = dllObject->animationCount;

		if (total) {
			int32 position = foundIndex % total;

			if (dllObject->animationTable) {
				animation = dllObject->animationTable[position];
			} else {
				animation = dllObject->animationHead;

				int32 step = 0;

				while (animation && position != step) {
					animation = static_cast<E3d::Animation *>(animation->nextLink);
					++step;
				}
			}
		}

		entry->animation = animation;

		if (!animation) {
			warning("Entity::buildAnimTable(): animation '%s' of body '%s' is missing", names[i], dllObject->name);
			entry = reinterpret_cast<AnimTableEntry *>(reinterpret_cast<uint8 *>(entry) + sizeof(AnimTableEntry));

			continue;
		}

		entry->frameCount = animation->frameCount;
		entry->distance = animation->distance;
		entry->direction.x = animation->direction.x;
		entry->direction.y = animation->direction.y;
		entry->direction.z = animation->direction.z;
		entry->startPosition.x = animation->startPosition.x;
		entry->startPosition.y = animation->startPosition.y;
		entry->startPosition.z = animation->startPosition.z;

		Vec3 forward(0.0f, 0.0f, -1.0f);
		Vec3 transformed(0.0f, 0.0f, 0.0f);

		forward.transformByRows(reinterpret_cast<Matrix3 *>(&animation->startMatrix), &transformed);
		entry->forward = transformed;
		memcpy(entry->startMatrix.m, animation->startMatrix.m, sizeof(entry->startMatrix.m));
		++entry;
	}

	animTable = entries;

	return entries;
}

void Entity::setFlag(int flag, int enable) {
	if ((flag & 0xFFFF0000) != 0) {
		uint32 selector = (uint32)flag & 0xFF0000;

		if (selector != 0) {
			E3d::ObjectNode *node = dllObject->parts.head;

			while (node) {
				E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

				if (part->kindTag == E3d::kTagMesh) {
					E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->object);

					switch (selector) {
					case 0x10000:
						if (enable) {
							mesh->flags |= 0x2000;
						} else {
							mesh->flags &= ~0x2000u;
						}

						break;

					case 0x30000:
						if ((mesh->flags & kMeshFlagSkinBone) != 0) {
							mesh = static_cast<E3d::SkinBone *>(mesh->attachment)->flesh;
						}

						if (enable) {
							mesh->flags &= ~2u;
						} else {
							mesh->flags |= 2;
						}

						break;

					case 0x40000:
						if ((mesh->flags & kMeshFlagSkinBone) != 0) {
							mesh = static_cast<E3d::SkinBone *>(mesh->attachment)->flesh;
						}

						if (enable) {
							mesh->flags &= ~4u;
						} else {
							mesh->flags |= 4;
						}

						break;

					default:
						break;
					}
				}

				if (part->kindTag == E3d::kTagCamera) {
					E3d::Camera *camera = static_cast<E3d::Camera *>(part->object);

					if (selector == 327680) {
						if (enable) {
							camera->flags |= 0x400;
						} else {
							camera->flags &= ~0x400u;
						}
					} else if (selector == 393216) {
						if (enable) {
							camera->flags |= 0x200;
						} else {
							camera->flags &= ~0x200u;
						}
					}
				}

				if (part->kindTag == E3d::kTagLight) {
					E3d::Light *light = static_cast<E3d::Light *>(part->object);

					if (selector == 0x20000) {
						if (enable) {
							light->flags &= ~2u;
						} else {
							light->flags |= 2;
						}
					}
				}

				node = part->nextLink;
			}
		}

		uint32 group = (uint32)flag & 0xFF000000;

		if (group == 0x1000000) {
			if (enable) {
				dllObject->flags &= 0xFFFFFFEF;
			} else {
				dllObject->flags |= 0x10;
			}
		} else if (group == 0x2000000) {
			E3d::BodyPart *part = static_cast<E3d::BodyPart *>(dllObject->parts.head);

			if (!part) {
				warning("Entity::setFlag(): body '%s' has no part", dllObject->name);

				return;
			}

			if (enable) {
				part->flags |= 4;
			} else {
				part->flags &= 0xFFFFFFFB;
			}

			part->offset.x = 0.0f;
			part->offset.y = 0.0f;
			part->offset.z = 0.0f;
		}
	} else {
		if ((flag & 0x20) != 0) {
			dllObject->unk0038 = enable;
		}

		if (enable) {
			flags = (uint32)flag | flags;
		} else {
			flags = ~(uint32)flag & flags;
		}
	}
}

char *Entity::nameOf(int unused1, Entity *entity, int unused2) {
	if (entity) {
		return entity->getName();
	}

	return nullptr;
}

int Entity::testFlag(int flag) {
	if ((flag & 0xFFFF0000) != 0) {
		uint32 selector = (uint32)flag & 0xFF0000;

		if (selector == 0) {
			return 0;
		}

		E3d::ObjectNode *node = dllObject->parts.head;

		while (node) {
			E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

			if (part->kindTag == E3d::kTagCamera) {
				E3d::Camera *camera = static_cast<E3d::Camera *>(part->object);

				if (selector == 327680) {
					if ((camera->flags & 0x400) != 0) {
						return 1;
					}
				} else if (selector == 393216 && (camera->flags & 0x200) != 0) {
					return 1;
				}
			}

			if (part->kindTag == E3d::kTagLight && selector == 0x20000 && (static_cast<E3d::Light *>(part->object)->flags & 2) == 0) {
				return 1;
			}

			node = part->nextLink;
		}

		return 0;
	}

	return (flag & flags) != 0;
}

int Entity::queryState(char which) {
	Scene *scene = g_engine->lucifer->currentScene;
	E3d::E3dApi *api = g_engine->lucifer->api;

	if ((which & 1) != 0) {
		E3d::ObjectNode *node = dllObject->parts.head;
		int mask = 1024;

		if (node) {
			while (node) {
				E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

				if (part->kindTag == E3d::kTagMesh) {
					E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->object);

					mesh->currentPass = 0;
					mesh->currentProjectedVertices = mesh->projectedVertices[0];

					if (g_engine->lucifer->currentSceneCameraBody) {
						api->updateMeshForCamera(mesh, g_engine->lucifer->currentSceneCameraBody, scene->e3dScene);
					}

					mask = (uint16)mesh->passFlags[0] & 0x400 & (uint16)mask;
				}

				node = part->nextLink;
			}

			if (!mask) {
				return 1;
			}
		}
	} else if ((which & 2) != 0) {
		E3d::ObjectNode *node = dllObject->parts.head;

		if (!node) {
			return 1;
		}

		while (true) {
			E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

			if (part->kindTag == E3d::kTagMesh) {
				E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->object);
				uint32 meshFlags = mesh->flags;

				if ((meshFlags & 1) == 0 || ((meshFlags & kMeshFlagSkinBone) != 0 && (static_cast<E3d::SkinBone *>(mesh->attachment)->flesh->flags & 1) == 0)) {
					break;
				}
			}

			if (part->kindTag == E3d::kTagLight && (static_cast<E3d::Light *>(part->object)->flags & 2) == 0) {
				break;
			}

			node = part->nextLink;

			if (!node) {
				return 1;
			}
		}
	} else if ((which & 4) != 0) {
		E3d::ObjectNode *node = dllObject->parts.head;

		if (!node) {
			return 1;
		}

		while (true) {
			E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

			if (part->kindTag == E3d::kTagMesh) {
				E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->object);
				uint32 meshFlags = mesh->flags;

				if ((meshFlags & 0x10000000) == 0 || ((meshFlags & kMeshFlagSkinBone) != 0 && (static_cast<E3d::SkinBone *>(mesh->attachment)->flesh->flags & 0x10000000) == 0)) {
					break;
				}
			}

			if (part->kindTag == E3d::kTagLight && (static_cast<E3d::Light *>(part->object)->flags & 0x1000) == 0) {
				break;
			}

			node = part->nextLink;

			if (!node) {
				return 1;
			}
		}
	} else {
		if ((which & 8) != 0) {
			return (dllObject->flags >> 3) & 1;
		}

		if ((which & 0x10) != 0) {
			return (dllObject->flags >> 4) & 1;
		}
	}

	return 0;
}

int Entity::setVisibility(char which, int visible) {
	E3d::E3dApi *api = g_engine->lucifer->api;

	if ((which & 2) != 0) {
		E3d::ObjectNode *node = dllObject->parts.head;

		while (node) {
			E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

			if (part->kindTag == E3d::kTagMesh) {
				E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->object);

				if (visible) {
					api->setMeshFlags(mesh, 1);

					if ((mesh->flags & kMeshFlagSkinBone) != 0) {
						api->setMeshFlags(static_cast<E3d::SkinBone *>(mesh->attachment)->flesh, 1);
					}
				} else {
					api->clearMeshFlags(mesh, 1);

					if ((mesh->flags & kMeshFlagSkinBone) != 0) {
						api->clearMeshFlags(static_cast<E3d::SkinBone *>(mesh->attachment)->flesh, 1);
					}
				}
			}

			if (part->kindTag == E3d::kTagLight) {
				E3d::Light *light = static_cast<E3d::Light *>(part->object);

				if (visible) {
					light->flags = light->flags | 2;
				} else {
					light->flags = light->flags & 0xFFFFFFFD;
				}
			}

			node = part->nextLink;
		}
	}

	if ((which & 4) != 0) {
		E3d::ObjectNode *node = dllObject->parts.head;

		while (node) {
			E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

			if (part->kindTag == E3d::kTagMesh) {
				E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->object);

				if (visible) {
					api->setMeshFlags(mesh, 0x10000000);

					if ((mesh->flags & kMeshFlagSkinBone) != 0) {
						api->setMeshFlags(static_cast<E3d::SkinBone *>(mesh->attachment)->flesh, 0x10000000);
					}
				} else {
					api->clearMeshFlags(mesh, 0x10000000);

					if ((mesh->flags & kMeshFlagSkinBone) != 0) {
						api->clearMeshFlags(static_cast<E3d::SkinBone *>(mesh->attachment)->flesh, 0x10000000);
					}
				}
			}

			if (part->kindTag == E3d::kTagLight) {
				E3d::Light *light = static_cast<E3d::Light *>(part->object);

				if (visible) {
					light->flags = light->flags | 0x1000;
				} else {
					light->flags = light->flags & 0xFFFFEFFF;
				}
			}

			node = part->nextLink;
		}
	}

	if ((which & 8) != 0) {
		if (visible) {
			dllObject->flags = dllObject->flags | 8;
		} else {
			dllObject->flags = dllObject->flags & 0xFFFFFFF7;
		}
	}

	if ((which & 0x10) != 0) {
		if (visible) {
			dllObject->flags = dllObject->flags | 0x10;

			return 1;
		}

		dllObject->flags = dllObject->flags & 0xFFFFFFEF;
	}

	return 1;
}

int Entity::isLinkedTo(Entity *other) {
	if (!other) {
		return 0;
	}

	E3d::ObjectNode *node = other->dllObject->parts.head;
	E3d::ObjectNode *own = firstChild->object;

	while (node) {
		E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

		if (part->kindTag == E3d::kTagMesh) {
			E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->object);

			if ((mesh->flags & kMeshFlagSkinBone) != 0 && static_cast<E3d::SkinBone *>(mesh->attachment)->flesh == own) {
				return 1;
			}
		}

		node = part->nextLink;
	}

	return 0;
}

LookAt *Entity::createLookAt(int mask, const char *childName, const char *options, int unused) {
	E3d::ObjectNode *node = dllObject->parts.head;

	while (node && scumm_stricmp(childName, node->name) != 0) {
		node = node->nextLink;
	}

	if (!node) {
		g_engine->debugLog->logError("non trovo l'object %s nell'ntt %s", childName, getName());

		return nullptr;
	}

	E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);
	LookAt *data = static_cast<LookAt *>(part->lookAtData);

	if (!data) {
		data = new LookAt();
		data->posed = 0;
		data->settled = 0;
		data->flags = 0;
		data->fovX = 140.0f;
		data->fovY = 170.0f;
		data->blend = -1.0f;
		data->blendSpeed = 0.1f;
		data->unk60 = 0;
		data->unk64 = 0;
		data->unk68 = -1.0f;
		data->eye.x = 0.0f;
		data->eye.y = 0.0f;
		data->eye.z = 0.0f;
		part->lookAtData = data;
	}

	data->flags |= (uint32)mask;
	lookAtFlagMask |= (uint32)mask;

	if (options) {
		TextStream stream(g_engine->textContext);
		char token[TextStream::kTokenBufferSize];

		stream.openMemory(options, -1);

		while (stream.getToken(0, token) >= 0) {
			if (scumm_stricmp(token, "fovx") == 0) {
				stream.readFloat(&data->fovX, 0);
			} else if (scumm_stricmp(token, "fovy") == 0) {
				stream.readFloat(&data->fovY, 0);
			} else if (scumm_stricmp(token, "fov") == 0) {
				stream.readFloat(&data->fovX, 0);
				stream.readFloat(&data->fovY, 0);
			} else if (scumm_stricmp(token, "eye") != 0) {
				if (scumm_stricmp(token, "blendspeed") == 0) {
					stream.readFloat(&data->blendSpeed, 0);
				}
			} else if (stream.readFloat(&data->eye.x, 0)) {
				if (stream.readFloat(&data->eye.y, 0)) {
					stream.readFloat(&data->eye.z, 0);
				}
			}
		}
	}

	part->flags |= 0x10;
	part->poseCallback = LookAt::updateCallback;
	part->lookAtData = data;
	data->entity = this;
	lookAt = data;

	return data;
}

void Entity::dispatchFrameCallbacks(E3d::Body *body, int time, int frames) {
	Entity *entity = reinterpret_cast<Entity *>(body->userData);

	if (!time) {
		if (entity->frameCallbackStart) {
			entity->frameCallbackStart(entity, entity->frameCallbackData, 0, frames);
		}
	}

	if (entity->frameCallbackStep && time > 0) {
		if (time < frames) {
			entity->frameCallbackStep(entity, entity->frameCallbackData, time, frames);
		}
	}

	if (time == frames) {
		if (entity->frameCallbackEnd) {
			entity->frameCallbackEnd(entity, entity->frameCallbackData, time, frames);
		}
	}
}

void Entity::setFrameCallbacks(int which, EntityFrameCallback callback, void *userData) {
	frameCallbackData = userData;
	dllObject->userData = reinterpret_cast<char **>(this);

	if (which) {
		if (which == 1) {
			frameCallbackEnd = callback;
		} else if (which == 2) {
			frameCallbackStep = callback;
		}
	} else {
		frameCallbackStart = callback;
	}

	dllObject->startCallback = dispatchFrameCallbacks;
	dllObject->tickCallback = dispatchFrameCallbacks;
	dllObject->endCallback = dispatchFrameCallbacks;
}

void Entity::childHookCallback(E3d::BodyPart *part, int time, int frames) {
	E3d::BodyPart *parent = part->parent;
	ChildHookCallback hook = reinterpret_cast<ChildHookCallback>(part->hookFunction);

	if (parent) {
		hook(part->hookData, parent->matrixPointer, parent->positionPointer, part->matrixPointer, part->positionPointer, time, frames);
	} else {
		hook(part->hookData, nullptr, nullptr, part->matrixPointer, part->positionPointer, time, frames);
	}
}

void Entity::setChildHook(const char *childName, ChildHookCallback hook, void *userData) {
	E3d::ObjectNode *node = dllObject->parts.head;

	if (!node) {
		return;
	}

	while (scumm_stricmp(childName, node->name) != 0) {
		node = node->nextLink;

		if (!node) {
			return;
		}
	}

	E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

	if (hook) {
		part->hookFunction = reinterpret_cast<void *>(hook);
		part->hookData = userData;
		part->flags |= 0x10;
		part->poseCallback = childHookCallback;
	} else {
		part->flags &= 0xFFFFFFEF;
		part->hookFunction = nullptr;
		part->hookData = nullptr;
		part->poseCallback = nullptr;
	}
}

void Entity::clearChildHooks() {
	E3d::ObjectNode *node = dllObject->parts.head;

	while (node) {
		E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

		part->flags &= 0xFFFFFFEF;
		part->hookFunction = nullptr;
		part->hookData = nullptr;
		part->poseCallback = nullptr;
		node = part->nextLink;
	}
}

int Entity::linkBody(Entity *child, const char *partName) {
	if (!child) {
		return 0;
	}

	E3d::ObjectNode *node = dllObject->parts.head;

	if (!node) {
		return 0;
	}

	while (scumm_stricmp(partName, node->name) != 0) {
		node = node->nextLink;

		if (!node) {
			return 0;
		}
	}

	child->firstChild->parent = static_cast<E3d::BodyPart *>(node);
	child->dllObject->flags |= 0x40;

	return 1;
}

int Entity::attachChild(Entity *child, const char *childPartName, const char *partName) {
	if (!child) {
		return 0;
	}

	E3d::ObjectNode *node = dllObject->parts.head;

	if (!node) {
		return 0;
	}

	while (scumm_stricmp(partName, node->name) != 0) {
		node = node->nextLink;

		if (!node) {
			return 0;
		}
	}

	E3d::ObjectNode *childNode = child->dllObject->parts.head;

	if (!childNode) {
		return 0;
	}

	while (scumm_stricmp(childPartName, childNode->name) != 0) {
		childNode = childNode->nextLink;

		if (!childNode) {
			return 0;
		}
	}

	static_cast<E3d::BodyPart *>(node)->copyLinks(static_cast<E3d::MeshPart *>(childNode));

	return 1;
}

int Entity::reparentChild(Entity *child, const char *childPartName, const char *partName) {
	if (!child) {
		return 0;
	}

	E3d::ObjectNode *node = dllObject->parts.head;

	if (!node) {
		return 0;
	}

	while (scumm_stricmp(partName, node->name) != 0) {
		node = node->nextLink;

		if (!node) {
			return 0;
		}
	}

	E3d::ObjectNode *childNode = child->dllObject->parts.head;

	if (!childNode) {
		return 0;
	}

	while (scumm_stricmp(childPartName, childNode->name) != 0) {
		childNode = childNode->nextLink;

		if (!childNode) {
			return 0;
		}
	}

	static_cast<E3d::BodyPart *>(childNode)->parent = static_cast<E3d::BodyPart *>(node);

	return 1;
}

int Entity::unlinkBody() {
	firstChild->parent = nullptr;
	dllObject->flags &= ~0x40u;

	return 1;
}

E3d::Mesh *Entity::getChildPayload(const char *childName) {
	E3d::ObjectNode *node = dllObject->parts.head;

	if (!node) {
		return nullptr;
	}

	while (scumm_stricmp(childName, node->name) != 0) {
		node = node->nextLink;

		if (!node) {
			return nullptr;
		}
	}

	return static_cast<E3d::Mesh *>(static_cast<E3d::BodyPart *>(node)->object);
}

EntityFilm *Entity::findFilm(const char *name) {
	E3d::NodeListEntry *entry = static_cast<E3d::NodeListEntry *>(dllObject->sensorSets.findByName(name, E3d::kTagSensorSet));

	if (entry) {
		return static_cast<EntityFilm *>(static_cast<E3d::SensorSet *>(entry->item)->userPointer);
	}

	return nullptr;
}

EntityFilm *Entity::attachFilm(const char *name, EntityFilmCallback callback, void *userData) {
	E3d::NodeListEntry *entry = static_cast<E3d::NodeListEntry *>(dllObject->sensorSets.findByName(name, E3d::kTagSensorSet));

	if (!entry) {
		return nullptr;
	}

	E3d::SensorSet *sensor = static_cast<E3d::SensorSet *>(entry->item);
	EntityFilm *attached = new EntityFilm();

	attached->sensor = sensor;
	attached->entity = this;
	attached->callback = callback;
	attached->userData = userData;
	sensor->callback = EntityFilm::filmCallback;
	sensor->userPointer = attached;
	film = attached;

	return attached;
}

int Entity::advanceAnimation(int ticks) {
	return g_engine->lucifer->api->advanceAnimation(dllObject, ticks);
}

EntitySet::EntitySet(const char *setName) {
	patternStream = new TextStream(g_engine->textContext);
	count = 0;
	head = nullptr;
	tail = nullptr;
	Common::strlcpy(name, setName, sizeof(name));
	liveCount = 0;
	memset(filterText, 0, sizeof(filterText));
	fillMode = 0;
	unk234 = 0;
	iterateMode = 0;
	patternText = nullptr;
	token[0] = 0;
	cursor = nullptr;
}

EntitySet::EntitySet() {
	patternStream = new TextStream(g_engine->textContext);
	count = 0;
	head = nullptr;
	tail = nullptr;
	Common::strlcpy(name, "entities", sizeof(name));
	liveCount = 0;
	memset(filterText, 0, sizeof(filterText));
	fillMode = 0;
	unk234 = 0;
	iterateMode = 0;
	patternText = nullptr;
	token[0] = 0;
	cursor = nullptr;
}

EntitySet::~EntitySet() {
	clear();
	delete patternStream;
	patternStream = nullptr;
}

int EntitySet::add(Entity *entity) {
	if (!find(entity->getName())) {
		int result = appendNode(entity);

		if (!result) {
			return result;
		}

		++liveCount;
	}

	return 1;
}

int EntitySet::addNoCheck(Entity *entity) {
	int result = appendNode(entity);

	if (result) {
		++liveCount;

		return 1;
	}

	return result;
}

int EntitySet::removeEntity(Entity *entity) {
	EntitySetNode *node = head;

	if (node) {
		while (entity != node->entity) {
			node = node->next;

			if (!node) {
				return 1;
			}
		}

		EntitySetNode *following = node->next;

		if (following) {
			EntitySetNode *previous = node->prev;

			if (previous) {
				previous->next = following;
				node->next->prev = node->prev;
			} else {
				head = following;
				node->next->prev = nullptr;
			}
		} else {
			EntitySetNode *previous = node->prev;

			if (!previous) {
				tail = nullptr;
				head = nullptr;
				count = 0;
				liveCount = liveCount - 1;

				return 1;
			}

			previous->next = nullptr;
			tail = node->prev;
		}

		--count;
		--liveCount;
	}

	return 1;
}

int EntitySet::removeByName(const char *entityName) {
	EntitySetNode *node = head;

	if (node) {
		while (scumm_stricmp(entityName, node->entity->getName()) != 0) {
			node = node->next;

			if (!node) {
				return 1;
			}
		}

		EntitySetNode *following = node->next;

		if (following) {
			EntitySetNode *previous = node->prev;

			if (previous) {
				previous->next = following;
				node->next->prev = node->prev;
			} else {
				head = following;
				node->next->prev = nullptr;
			}
		} else {
			EntitySetNode *previous = node->prev;

			if (!previous) {
				tail = nullptr;
				head = nullptr;
				count = 0;
				liveCount = liveCount - 1;

				return 1;
			}

			previous->next = nullptr;
			tail = node->prev;
		}

		--count;
		--liveCount;
	}

	return 1;
}

int EntitySet::clear() {
	EntitySetNode *node = head;

	while (node) {
		EntitySetNode *following = node->next;

		delete node;
		node = following;
	}

	head = nullptr;
	tail = nullptr;
	count = 0;
	liveCount = 0;

	return 1;
}

Entity *EntitySet::find(const char *entityName) {
	EntitySetNode *node = head;

	if (!node) {
		return nullptr;
	}

	while (true) {
		Entity *entity = node->entity;

		if (scumm_stricmp(entityName, entity->getName()) == 0) {
			return entity;
		}

		node = node->next;

		if (!node) {
			return nullptr;
		}
	}
}

int EntitySet::beginIterate(int mode, const char *pattern) {
	iterateMode = mode;

	if (!pattern) {
		iterateMode = 0;
	}

	if (iterateMode == 1) {
		patternStream->openMemory(pattern, -1);
		patternStream->setFlags(patternStream->getFlags() & ~(uint32)kTextMacros);
		patternText = pattern;
		unk234 = 0;
		cursor = nullptr;
	} else {
		cursor = head;
	}

	return 1;
}

int EntitySet::hasChar(const char *text, int character) {
	const char *current = text;
	char value = *text;

	if (!value) {
		return 0;
	}

	while (value != character) {
		value = *++current;

		if (!value) {
			return 0;
		}
	}

	return 1;
}

Entity *EntitySet::next() {
	while (true) {
		int modeValue = iterateMode;

		if (!modeValue) {
			break;
		}

		if (modeValue != 1) {
			return nullptr;
		}

		bool scanList = false;

		if (!cursor) {
			if (patternStream->getToken(0, token) < 0) {
				return nullptr;
			}

			Entity *found = find(token);

			if (found) {
				return found;
			}

			if (hasChar(token, 42)) {
				cursor = head;
				scanList = true;
			}
		} else {
			scanList = true;
		}

		if (scanList) {
			EntitySetNode *node = cursor;
			Entity *entity = node->entity;

			cursor = node->next;

			if (!TokenReader::matchWildcardLowerAlt(token, entity->getName())) {
				return entity;
			}
		}
	}

	EntitySetNode *node = cursor;

	if (!node) {
		return nullptr;
	}

	Entity *entity = node->entity;

	cursor = node->next;

	return entity;
}

int EntitySet::appendNode(Entity *entity) {
	EntitySetNode *node = new EntitySetNode();

	node->entity = nullptr;
	node->next = nullptr;
	node->unk0 = 0;
	node->prev = nullptr;
	node->unk8 = 0;

	if (entity) {
		node->entity = entity;
	}

	if (head) {
		tail->next = node;
		node->prev = tail;
		node->next = nullptr;
		tail = node;
		++count;
	} else {
		head = node;
		tail = node;
		node->next = nullptr;
		node->prev = nullptr;
		count = 1;
	}

	return 1;
}

BodyHandle::BodyHandle(E3d::Scene *scene, E3d::Mesh *mesh, Entity *owner) {
	entity = owner;
	e3dScene = scene;
	body = mesh;
	mesh->flags |= 6;
	name = mesh->name;
	vertexCount = mesh->vertexCount;
	faceCount = mesh->faceCount;
	groupCount = mesh->groupCount;
	initialVertexCount = vertexCount;
	initialFaceCount = faceCount;
	initialGroupCount = groupCount;
	rotation = &mesh->rotation;
	position = &mesh->position;
	vertices = mesh->vertices;
	lightAccumulators = mesh->lightAccumulators;
	faceVertexIndices = mesh->faceVertexIndices;
	faceUvs = mesh->faceUvs;
}

Entity *BodyHandle::getEntity() {
	return entity;
}

E3d::MeshGroup *BodyHandle::getSubMesh(int index, uint32 *firstFace, int *faceCountOut) {
	E3d::MeshGroup *group = &static_cast<E3d::MeshGroup *>(body->groups)[index];

	if (firstFace) {
		*firstFace = (uint32)group->firstIndexOffset / 6u;
	}

	if (faceCountOut) {
		*faceCountOut = group->faceCount;
	}

	return group;
}

uint32 BodyHandle::setSubMesh(int index, const char *materialName, int firstFace, int faceCountIn) {
	E3d::MeshGroup *group = &static_cast<E3d::MeshGroup *>(body->groups)[index];

	group->firstIndexOffset = 6 * firstFace;
	group->faceCount = faceCountIn;

	uint32 length = (uint32)strlen(materialName) + 1;

	if (length > sizeof(group->materialName)) {
		warning("BodyHandle::setSubMesh(): material name '%s' does not fit", materialName);
		length = sizeof(group->materialName);
	}

	memcpy(group->materialName, materialName, length);

	return length;
}

int BodyHandle::addToScene() {
	body->flags &= ~0x80u;

	return g_engine->lucifer->api->prepareMesh(e3dScene, body);
}

E3d::FlcPlayer *FlcPlayer::create(int flags, const char *fileName, E3d::PixelFormat *format, int width, int height, int pitch, int delay) {
	return E3d::FlcPlayer::create(g_engine->lucifer->api, flags, fileName, format, width, height, pitch, delay);
}

E3d::FlcPlayer *FlcPlayer::rewind(E3d::FlcPlayer *player) {
	return E3d::FlcPlayer::rewind(player);
}

void FlcPlayer::destroy(E3d::FlcPlayer *player) {
	E3d::FlcPlayer::destroy(player);
}

void FlcPlayer::freePalette(E3d::FlcPlayer *player) {
	if ((player->format.flags & 1) != 0) {
		if (player->format.palette) {
			free(player->format.palette);
			player->format.palette = nullptr;
		}
	}
}

int FlcPlayer::nextFrame(E3d::FlcPlayer *player, uint8 *buffer) {
	return E3d::FlcPlayer::decodeFrame(player, buffer);
}

Layer::Layer(void *layerObject, int layerKind) {
	kind = layerKind;
	object = layerObject;
	pitch = 0;
	height = 0;
	width = 0;
	bytesPerPixel = 0;
	player = nullptr;
	font = nullptr;
	frameDelay = 0;
	frameCountdown = 0;

	if (layerKind == 1) {
		E3d::Texture *texture = static_cast<E3d::Material *>(layerObject)->texture;

		if (texture) {
			width = texture->width;
			height = texture->height;
			pitch = texture->pitch;
			bytesPerPixel = texture->pixelFormat.bytesPerPixel;
		}
	} else if (layerKind == 3) {
		E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(layerObject);

		width = pixmap->width;
		height = pixmap->height;
		pitch = pixmap->pitch;
		bytesPerPixel = pixmap->format->format.bytesPerPixel;
	}
}

void Layer::refreshSize() {
	if (kind == 3) {
		E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(object);

		width = pixmap->width;
		height = pixmap->height;
		pitch = pixmap->pitch;
	}
}

void *Layer::lock() {
	if (kind != 1) {
		if (kind == 3) {
			static_cast<E3d::Pixmap *>(object)->getBuffer(0, -1);
		}

		return nullptr;
	}

	E3d::Texture *texture = static_cast<E3d::Material *>(object)->texture;

	if (!texture) {
		return nullptr;
	}

	return texture->lock(0);
}

int Layer::unlock() {
	if (kind == 1) {
		E3d::Texture *texture = static_cast<E3d::Material *>(object)->texture;

		if (texture) {
			texture->unlock(0);
		}

		return 0;
	}

	if (kind == 3) {
		return static_cast<E3d::Pixmap *>(object)->unlock(0, -1) ? 1 : 0;
	}

	return kind - 3;
}

int Layer::setColor(int color, int overlay) {
	E3d::E3dApi *api = g_engine->lucifer->api;
	float red = (float)((double)((color >> 16) & 0xFF) * 0.00392156862745098);
	float green = (float)((double)((color >> 8) & 0xFF) * 0.00392156862745098);
	float blue = (float)((double)(color & 0xFF) * 0.00392156862745098);

	if (kind == 1) {
		E3d::Material *material = static_cast<E3d::Material *>(object);

		material->diffuse.r = red;
		material->diffuse.g = green;
		material->diffuse.b = blue;

		return api->refreshMaterial(material);
	}

	if (kind == 3) {
		E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(object);

		if (overlay) {
			E3d::FontContext *context = pixmap->fontContext;

			if (context) {
				context->color.r = red;
				context->color.g = green;
				context->color.b = blue;
				context->color.a = 1.0f;
			}
		} else {
			pixmap->masterColor.r = red;
			pixmap->masterColor.g = green;
			pixmap->masterColor.b = blue;
			pixmap->masterColor.a = (float)((double)((color >> 24) & 0xFF) * 0.00392156862745098);
		}
	}

	return color;
}

int Layer::setTexture(E3d::FlcPlayer *newPlayer, int unused, int delay) {
	int value = delay;

	player = newPlayer;

	if (delay <= 0) {
		value = 1;
	}

	frameDelay = value;
	frameCountdown = value;
	FlcPlayer::rewind(newPlayer);

	return 0;
}

int Layer::refresh() {
	if (player) {
		FlcPlayer::rewind(player);
	}

	return 0;
}

E3d::FlcPlayer *Layer::loadTexture(const char *fileName, int loop, int delay) {
	E3d::E3dApi *api = g_engine->lucifer->api;
	Common::String savedDirectory(api->paths.getCurrentDirectory());
	E3d::Texture *texture = nullptr;

	if (kind == 1) {
		texture = static_cast<E3d::Material *>(object)->texture;
	}

	if (texture) {
		api->paths.changeDirectory(texture->path);
	} else {
		warning("Layer::loadTexture(): layer has no texture");
	}

	player = FlcPlayer::create((loop != 0 ? 4 : 0) | 1, fileName, texture ? &texture->pixelFormat : nullptr, width, height, pitch, 0);

	int value = delay;

	if (delay <= 0) {
		value = 1;
	}

	frameDelay = value;
	frameCountdown = value;
	g_engine->lucifer->changeDirectory(savedDirectory.c_str());

	return player;
}

int Layer::tick() {
	if (player) {
		int countdown = frameCountdown;

		if (countdown <= 0) {
			uint8 *buffer = static_cast<uint8 *>(lock());

			FlcPlayer::nextFrame(player, buffer);
			unlock();
		} else {
			int remaining = countdown - 1;

			frameCountdown = remaining;

			if (remaining <= 0) {
				frameCountdown = frameDelay;

				uint8 *buffer = static_cast<uint8 *>(lock());

				FlcPlayer::nextFrame(player, buffer);
				unlock();
			}
		}
	}

	return 1;
}

int Layer::savePixmap(const char *fileName) {
	if (kind == 3) {
		return g_engine->lucifer->api->savePixmap(static_cast<E3d::Pixmap *>(object), fileName) ? 1 : 0;
	}

	return 0;
}

int Layer::loadPixmap(const char *fileName) {
	if (kind == 3) {
		return g_engine->lucifer->api->loadPixmap(static_cast<E3d::Pixmap *>(object), fileName) ? 1 : 0;
	}

	return 0;
}

void Layer::copyFrom(Layer *source) {
	if (kind == 3 && source->kind == 3) {
		float rect[4] = { 0.0f, 0.0f, 1.0f, 1.0f };

		g_engine->lucifer->api->stretchPixmap(static_cast<E3d::Pixmap *>(source->object), static_cast<E3d::Pixmap *>(object), rect);

		return;
	}

	if (width == source->width && height == source->height && bytesPerPixel == source->bytesPerPixel) {
		uint8 *destinationRow = static_cast<uint8 *>(lock());

		if (destinationRow) {
			uint8 *sourceRow = static_cast<uint8 *>(source->lock());

			if (sourceRow) {
				for (int y = 0; y < height; y++) {
					memcpy(destinationRow, sourceRow, width * bytesPerPixel);
					sourceRow += source->pitch;
					destinationRow += pitch;
				}

				unlock();
				source->unlock();
			} else {
				unlock();
			}
		}
	}
}

int Layer::setState(int which, int value) {
	if (kind == 1) {
		if (which == 1) {
			E3d::Texture *texture = static_cast<E3d::Material *>(object)->texture;

			if (texture->subTextures) {
				return g_engine->lucifer->api->setTextureFrame(texture, value);
			}
		}

		return which - 1;
	}

	if (kind == 3) {
		if (!which) {
			E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(object);

			pixmap->flags = pixmap->flags & 0xFFFFFFBF | ((value == 0) << 6);

			return (int)pixmap->flags;
		}

		return which;
	}

	return kind - 3;
}

bool Layer::setFont(const char *fontName, float scaleX, float scaleY) {
	E3d::E3dApi *api = g_engine->lucifer->api;

	font = api->findFont(fontName);

	if (!font) {
		return false;
	}

	E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(object);

	if (!pixmap->fontContext) {
		api->initTextContext(pixmap, font);
	}

	if (scaleX > 0.0f) {
		pixmap->fontContext->scaleX = scaleX;
	}

	if (scaleY > 0.0f) {
		pixmap->fontContext->scaleY = scaleY;
	}

	return true;
}

int Layer::fillRect(float x0, float y0, float x1, float y1) {
	if (kind == 3) {
		float rect[4];

		rect[0] = x0 * 0.0099999998f;
		rect[1] = y0 * 0.0099999998f;
		rect[2] = x1 * 0.0099999998f;
		rect[3] = y1 * 0.0099999998f;

		return g_engine->lucifer->api->clearPixmapRect(static_cast<E3d::Pixmap *>(object), rect);
	}

	return 0;
}

int Layer::draw() {
	if (kind == 3) {
		return g_engine->lucifer->api->drawPixmap(static_cast<E3d::Pixmap *>(object), g_engine->lucifer->currentScene->e3dScene);
	}

	return 0;
}

double Layer::printfColored(Layer *layer, float x, float y, int color, const char *format, ...) {
	va_list arguments;
	char buffer[2048];

	va_start(arguments, format);
	vsnprintf(buffer, sizeof(buffer), format, arguments);
	va_end(arguments);

	if (layer->kind == 3) {
		E3d::Font *textFont = layer->font;
		E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(layer->object);

		if (textFont) {
			if (!pixmap->fontContext) {
				g_engine->lucifer->api->initTextContext(pixmap, textFont);
			}

			layer->setColor(color, 1);

			float scaledX = (float)((double)x * 0.01);
			float scaledY = (float)((double)y * 0.01);

			g_engine->lucifer->api->drawText(pixmap, buffer, textFont, scaledX, scaledY, 2.0f);
		}
	}

	return 0.0;
}

void Layer::printfAt(Layer *layer, float *x, float *y, const char *format, ...) {
	va_list arguments;
	char buffer[2048];

	va_start(arguments, format);
	vsnprintf(buffer, sizeof(buffer), format, arguments);
	va_end(arguments);

	if (layer->kind == 3) {
		E3d::Font *textFont = layer->font;
		E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(layer->object);

		if (textFont) {
			if (!pixmap->fontContext) {
				g_engine->lucifer->api->initTextContext(pixmap, textFont);
			}

			float scaledY = *y * 0.0099999998f;
			float scaledX = *x * 0.0099999998f;

			g_engine->lucifer->api->drawText(pixmap, buffer, textFont, scaledX, scaledY, 0.0f);
			*x = textFont->textWidth * 100.0f;
			*y = textFont->textHeight * 100.0f;
		}
	}
}

void Layer::setOrigin(float x, float y) {
	if (kind == 3) {
		E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(object);

		if ((pixmap->flags & 0x80) != 0) {
			pixmap->layer.rectA.x = (float)((double)x * 0.01);
			pixmap->layer.rectA.y = (float)((double)y * 0.01);
		}
	}
}

void Layer::setRect(char style, float x0, float y0, float x1, float y1) {
	if (kind == 3) {
		E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(object);

		if ((pixmap->flags & 0x80) != 0) {
			pixmap->layer.rectA.x = (float)((double)x0 * 0.01);
			pixmap->layer.rectA.y = (float)((double)y0 * 0.01);
			pixmap->layer.rectA.z = (float)((double)x1 * 0.01);
			pixmap->layer.rectA.w = (float)((double)y1 * 0.01);

			if (style) {
				pixmap->layer.mode = 5;
			} else {
				pixmap->layer.mode = 3;
			}
		}
	}
}

Scene::Scene(const char *sceneName) {
	e3dScene = g_engine->lucifer->api->create(0, sceneName);
}

Scene::~Scene() {
	destroy();

	if (this == g_engine->lucifer->currentScene) {
		g_engine->lucifer->currentScene = nullptr;
	}
}

Entity *Scene::findEntity(const char *entityName) {
	return entities.find(entityName);
}

void Scene::setCameraByName(const char *name, int mode) {
	Entity *entity = findEntity(name);

	setCamera(entity, mode);
}

void Scene::destroy() {
	if (!e3dScene) {
		return;
	}

	Lucifer *lucifer = g_engine->lucifer;
	int32 total = entities.liveCount;
	Entity **list = new Entity *[total > 0 ? total : 1];
	int32 filled = 0;

	entities.beginIterate(0, 0);

	for (Entity *entity = entities.next(); entity; entity = entities.next()) {
		if (filled < total) {
			list[filled] = entity;
		} else {
			warning("Scene::destroy(): entity set holds more entities than its live count");
		}

		++filled;
	}

	entities.clear();

	for (int32 i = 0; i < total && i < filled; i++) {
		Entity *entity = list[i];

		if (entity) {
			entity->release();
			delete entity;
		}
	}

	delete[] list;
	shownObjects.clear();
	shownBodies.clear();

	LayerListNode *node = lucifer->layerListHead;

	while (node) {
		LayerListNode *following = node->next;

		if (node->layer) {
			delete node->layer;
			node->layer = nullptr;
		}

		if (node->slot) {
			*node->slot = nullptr;
		}

		delete node;
		node = following;
	}

	if (lucifer->layerListSortedArray) {
		free(lucifer->layerListSortedArray);
		lucifer->layerListSortedArray = nullptr;
	}

	lucifer->layerListHead = nullptr;
	lucifer->layerListTail = nullptr;
	lucifer->layerListCount = 0;
	lucifer->layerListUnused = 0;
	lucifer->api->destroyScene(e3dScene);
	e3dScene = nullptr;
}

int Scene::load(int unused) {
	E3d::E3dApi *api = g_engine->lucifer->api;
	const char *startScript = g_engine->lucifer->startScriptText;

	if (startScript) {
		runScript(startScript, 0);
	}

	int result = api->prepareScene(e3dScene) ? 1 : 0;

	if (result) {
		setViewport(0.0f, 0.0f, 100.0f, 100.0f);
		g_engine->debugLog->logError("\n*************************************************************");
		g_engine->debugLog->logError("Entities: %d\n", e3dScene->bodies.count);

		E3d::ObjectNode *node = e3dScene->bodies.head;

		while (node) {
			Entity *entity = new Entity(static_cast<E3d::Body *>(node), &entities);

			entities.add(entity);
			node = node->nextLink;
		}

		g_engine->debugLog->logError("\n*************************************************************\n");
		shownObjects.copyFrom(&e3dScene->bodiesAll);
		shownBodies.copyFrom(&e3dScene->meshesSorted);

		return 1;
	}

	return result;
}

Entity *Scene::getEntitySet(const char *pattern, int kind, int excludeFlags, EntitySet **result) {
	EntitySet *set = newEntitySet(1, pattern, "GetEntity_Set", kind, excludeFlags);

	if (set) {
		set->beginIterate(0, 0);

		Entity *first = set->next();

		if (result) {
			*result = set;
		} else {
			delete set;
		}

		return first;
	}

	if (result) {
		*result = nullptr;
	}

	return nullptr;
}

bool Scene::setMeshMorph(E3d::Mesh *mesh, E3d::Mesh *partnerA, E3d::Mesh *partnerB, double weight) {
	float value = (float)weight;

	return g_engine->lucifer->api->setMeshMorph(mesh, partnerA, partnerB, value) != 0;
}

EntitySet *Scene::newEntitySet(int mode, const char *pattern, const char *name, int kind, int excludeFlags) {
	EntitySet *set = new EntitySet(name);

	if (!set) {
		return nullptr;
	}

	fillEntitySet(set, mode, pattern, kind, excludeFlags);

	if (set->liveCount) {
		return set;
	}

	delete set;

	return nullptr;
}

int Scene::fillEntitySet(EntitySet *dest, int mode, const char *pattern, int kind, int excludeFlags) {
	if (!dest) {
		return 0;
	}

	dest->clear();

	if (pattern) {
		Common::strlcpy(dest->filterText, pattern, sizeof(dest->filterText));
	}

	dest->fillMode = mode;
	entities.beginIterate(mode, pattern);

	for (Entity *entity = entities.next(); entity; entity = entities.next()) {
		if ((!kind || entity->kind == kind) && (!excludeFlags || (excludeFlags & (int)entity->flags) == 0)) {
			dest->add(entity);
		}
	}

	return 1;
}

int Scene::resetTransient() {
	shownObjects.reset();
	shownBodies.reset();
	entities.beginIterate(0, 0);

	for (Entity *entity = entities.next(); entity; entity = entities.next()) {
		entity->setFlag(32, 0);
	}

	E3d::ObjectNode *node = e3dScene->lights.head;

	while (node) {
		static_cast<E3d::Light *>(node)->flags |= 2;
		node = node->nextLink;
	}

	return 0;
}

int Scene::showSet(EntitySet *set) {
	if (!set) {
		return 0;
	}

	set->beginIterate(0, 0);

	for (Entity *entity = set->next(); entity; entity = set->next()) {
		show(entity, 1);
	}

	return 1;
}

int Scene::show(Entity *entity, char alreadyShown) {
	if (!entity) {
		return 0;
	}

	if (alreadyShown && shownObjects.find(entity->dllObject)) {
		return 1;
	}

	int result = shownObjects.addUnique(entity->dllObject);

	if (!result) {
		return result;
	}

	entity->setFlag(32, 1);

	E3d::ObjectNode *node = entity->dllObject->parts.head;

	if (!node) {
		return 1;
	}

	while (node) {
		E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

		if (part->kindTag == E3d::kTagMesh) {
			E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->object);

			if (!shownBodies.find(mesh) && !shownBodies.addUnique(mesh)) {
				return g_engine->debugLog->logError("\n\nERROR NELLA ADDSINGLE\n\n");
			}

			if ((mesh->flags & kMeshFlagSkinBone) != 0) {
				mesh = static_cast<E3d::SkinBone *>(mesh->attachment)->flesh;
			}

			if (!shownBodies.find(mesh) && !shownBodies.addUnique(mesh)) {
				return g_engine->debugLog->logError("\n\nERROR NELLA ADDSINGLE\n\n");
			}
		}

		if (part->kindTag == E3d::kTagLight) {
			static_cast<E3d::Light *>(part->object)->flags &= ~2u;
		}

		node = part->nextLink;
	}

	return 1;
}

int Scene::showByName(const char *meshName) {
	E3d::ObjectNode *node = e3dScene->meshes.head;

	if (!node) {
		return 1;
	}

	while (scumm_stricmp(meshName, node->name) != 0) {
		node = node->nextLink;

		if (!node) {
			return 1;
		}
	}

	if (!shownBodies.find(node) && !shownBodies.addUnique(node)) {
		return g_engine->debugLog->logError("\n\nERROR NELLA ADDSINGLE\n\n");
	}

	return 1;
}

int Scene::hide(Entity *entity) {
	if (!entity) {
		return 0;
	}

	if (shownObjects.find(entity->dllObject)) {
		entity->setFlag(32, 0);

		ObjectList copy;

		copy.copyFrom(&shownObjects);
		resetTransient();

		for (E3d::NodeListEntry *entry = copy.head; entry; entry = entry->next) {
			if (entry->item != entity->dllObject) {
				Entity *shown = entities.find(static_cast<E3d::ObjectNode *>(entry->item)->name);

				show(shown, 1);
			}
		}
	}

	return 1;
}

int Scene::loadData(const char *path, char skipMask) {
	E3d::E3dApi *api = g_engine->lucifer->api;
	const char *extension = api->paths.getExtension(path);
	char buffer[256];

	if (extension == path) {
		Common::strlcpy(buffer, path, sizeof(buffer));
		Common::strlcat(buffer, ".p3d", sizeof(buffer));

		int result = api->loadBinary(e3dScene, buffer) ? 1 : 0;

		if (result) {
			Common::strlcpy(buffer, path, sizeof(buffer));
			Common::strlcat(buffer, ".anj", sizeof(buffer));
			result = api->loadBinary(e3dScene, buffer) ? 1 : 0;

			if (result) {
				static const char *const scripts[] = { ".mat", ".spr", ".seq", ".col" };

				for (int i = 0; i < 4; i++) {
					Common::strlcpy(buffer, path, sizeof(buffer));
					Common::strlcat(buffer, scripts[i], sizeof(buffer));
					api->loadScriptFile(e3dScene, buffer);
					e3dScene->namePrefix[0] = 0;
				}

				if ((skipMask & 1) == 0) {
					Common::strlcpy(buffer, path, sizeof(buffer));
					Common::strlcat(buffer, ".scn", sizeof(buffer));
					api->loadScriptFile(e3dScene, buffer);
					e3dScene->namePrefix[0] = 0;
				}

				Common::strlcpy(buffer, path, sizeof(buffer));
				Common::strlcat(buffer, ".shd", sizeof(buffer));
				api->loadScriptFile(e3dScene, buffer);
				e3dScene->namePrefix[0] = 0;
				Common::strlcpy(buffer, path, sizeof(buffer));
				Common::strlcat(buffer, ".lit", sizeof(buffer));
				api->loadScriptFile(e3dScene, buffer);
				e3dScene->namePrefix[0] = 0;

				if ((skipMask & 2) == 0) {
					Common::strlcpy(buffer, path, sizeof(buffer));
					Common::strlcat(buffer, ".par", sizeof(buffer));
					api->loadScriptFile(e3dScene, buffer);
					e3dScene->namePrefix[0] = 0;

					return 1;
				}

				return 1;
			}
		}

		return result;
	}

	int result = 0;

	if (scumm_stricmp(extension, ".jp") != 0) {
		scumm_stricmp(extension, ".jpo");
	}

	if ((scumm_stricmp(extension, ".p3d") != 0 && scumm_stricmp(extension, ".anj") != 0) || (result = api->loadBinary(e3dScene, path) ? 1 : 0) != 0) {
		if (scumm_stricmp(extension, ".mat") == 0 || scumm_stricmp(extension, ".scr") == 0 || scumm_stricmp(extension, ".spr") == 0 || scumm_stricmp(extension, ".seq") == 0 || scumm_stricmp(extension, ".col") == 0 || scumm_stricmp(extension, ".lit") == 0 || scumm_stricmp(extension, ".scn") == 0 || scumm_stricmp(extension, ".pil") == 0 || scumm_stricmp(extension, ".shd") == 0 || scumm_stricmp(extension, ".par") == 0) {
			result = api->loadScriptFile(e3dScene, path) ? 1 : 0;

			if (!result) {
				return result;
			}

			e3dScene->namePrefix[0] = 0;
		}

		return 1;
	}

	return result;
}

bool Scene::runScript(const char *text, int unused) {
	return g_engine->lucifer->api->runScript(e3dScene, text, nullptr) != 0;
}

bool Scene::resetParticles() {
	return runScript("ResetParticles", 0);
}

int Scene::makeCurrent(int unused) {
	g_engine->lucifer->currentScene = this;

	return 1;
}

int Scene::setViewport(float x0, float y0, float x1, float y1) {
	float rect[4];

	rect[0] = x0;
	rect[1] = y0;
	rect[2] = x1;
	rect[3] = y1;

	return g_engine->lucifer->api->setViewport(e3dScene, rect);
}

void Scene::setCamera(Entity *entity, int unused) {
	if (!entity) {
		return;
	}

	Lucifer *lucifer = g_engine->lucifer;
	char *entityName = entity->getName();
	E3d::Camera *camera = nullptr;
	E3d::ObjectNode *node = e3dScene->cameras.head;

	while (node) {
		if (scumm_stricmp(entityName, node->name) == 0) {
			camera = static_cast<E3d::Camera *>(node);
			break;
		}

		node = node->nextLink;
	}

	if (!camera) {
		E3d::ObjectNode *partNode = entity->dllObject->parts.head;

		while (partNode) {
			E3d::BodyPart *part = static_cast<E3d::BodyPart *>(partNode);

			if (part->kindTag == E3d::kTagCamera) {
				camera = static_cast<E3d::Camera *>(part->object);
			}

			partNode = part->nextLink;
		}
	}

	if (camera) {
		lucifer->api->selectCamera(e3dScene, camera->name);
		lucifer->currentSceneCameraBody = camera;
		lucifer->currentSceneCameraEntity = entity;
	}
}

E3d::ParticleSystem *Scene::findParticlesByName(const char *particleName) {
	E3d::ObjectNode *node = e3dScene->particleSystems.head;

	if (!node) {
		return nullptr;
	}

	while (scumm_stricmp(particleName, node->name) != 0) {
		node = node->nextLink;

		if (!node) {
			return nullptr;
		}
	}

	return static_cast<E3d::ParticleSystem *>(node);
}

E3d::Vec3 *Scene::findPhysicsForce(const char *forceName) {
	E3d::Force *force = static_cast<E3d::Force *>(e3dScene->physicsEnv->forces.find(forceName, E3d::kListString));

	if (force) {
		return &force->position;
	}

	g_engine->debugLog->logError("Cant find Phisic Force %s", forceName);

	return nullptr;
}

Entity *Scene::createObject(E3d::Body *source, const char *prefix, const char *newName) {
	E3d::Body *created = g_engine->lucifer->api->cloneBody(e3dScene, source, nullptr, const_cast<char *>(prefix));
	Entity *entity = new Entity(created, &entities);

	if (newName) {
		Common::strlcpy(entity->getName(), newName, sizeof(created->name));
	}

	entities.add(entity);

	return entity;
}

int Scene::initLayerList() {
	Lucifer *lucifer = g_engine->lucifer;

	lucifer->layerListCount = 0;
	lucifer->layerListTail = nullptr;
	lucifer->layerListHead = nullptr;
	lucifer->layerListUnused = 0;
	lucifer->layerListSortedArray = nullptr;

	return 0;
}

Layer *Scene::getLayer(const char *name, int kind, Layer **slot) {
	E3d::E3dApi *api = g_engine->lucifer->api;
	Lucifer *lucifer = g_engine->lucifer;
	Layer *layer = nullptr;

	switch (kind) {
	case 8: {
		E3d::Material *material = api->findMaterial(e3dScene, name);

		if (!material) {
			return nullptr;
		}

		layer = new Layer(material, 1);
		break;
	}

	case 9: {
		E3d::Pixmap *pixmap = api->findPixmap(e3dScene, name);

		if (!pixmap) {
			return nullptr;
		}

		layer = new Layer(pixmap, 3);
		break;
	}

	case 10: {
		E3d::Pixmap *pixmap = api->findPixmap(e3dScene, name);

		if (!pixmap) {
			return nullptr;
		}

		memset(pixmap->pipeline, 0, sizeof(pixmap->pipeline));
		pixmap->flags |= 0x80;
		pixmap->layer.pixmap = pixmap->target;
		pixmap->layer.renderInterface = e3dScene->selectedRenderInterface;
		pixmap->layer.mode = 3;
		pixmap->layer.rectB.x = 0.0f;
		pixmap->layer.rectB.y = 0.0f;
		pixmap->layer.rectB.z = 1.0f;
		pixmap->layer.rectB.w = 1.0f;
		pixmap->layer.rectA.x = 0.0f;
		pixmap->layer.rectA.y = 0.0f;
		pixmap->layer.rectA.z = 1.0f;
		pixmap->layer.rectA.w = 1.0f;
		layer = new Layer(pixmap, 3);
		break;
	}

	default:
		break;
	}

	LayerListNode *node = new LayerListNode();

	node->name[0] = 0;
	node->unk20 = 0;
	node->next = nullptr;
	node->prev = nullptr;
	node->layer = layer;
	node->slot = slot;

	if (lucifer->layerListHead) {
		lucifer->layerListTail->next = node;
		node->prev = lucifer->layerListTail;
		node->next = nullptr;
		lucifer->layerListTail = node;
		++lucifer->layerListCount;
	} else {
		lucifer->layerListHead = node;
		lucifer->layerListTail = node;
		node->next = nullptr;
		node->prev = nullptr;
		lucifer->layerListCount = 1;
	}

	return layer;
}

BodyHandle *Scene::cloneBody(const char *meshName, const char *spriteName) {
	int vertices;
	int triangles;
	int groups;
	int result = getBodySizes(meshName, &vertices, &triangles, &groups);

	if (!result) {
		return nullptr;
	}

	BodyHandle *sprite = createSprite(spriteName, vertices, triangles, groups);
	BodyHandle *source = wrapBody(meshName);

	if (!sprite || !source) {
		warning("Scene::cloneBody(): cannot clone '%s' into '%s'", meshName, spriteName);

		return nullptr;
	}

	int32 vertexOffset = 0;
	int32 lightOffset = 0;

	for (int32 i = 0; i < sprite->vertexCount; i++) {
		memcpy(reinterpret_cast<uint8 *>(sprite->vertices) + vertexOffset, reinterpret_cast<uint8 *>(source->vertices) + vertexOffset, 12);

		if (sprite->lightAccumulators) {
			memcpy(reinterpret_cast<uint8 *>(sprite->lightAccumulators) + lightOffset, reinterpret_cast<uint8 *>(source->lightAccumulators) + lightOffset, 16);
		}

		vertexOffset += 12;
		lightOffset += 16;
	}

	int32 faceOffset = 0;
	int32 uvOffset = 0;

	for (int32 i = 0; i < sprite->faceCount; i++) {
		memcpy(reinterpret_cast<uint8 *>(sprite->faceVertexIndices) + faceOffset, reinterpret_cast<uint8 *>(source->faceVertexIndices) + faceOffset, 6);

		if (source->faceUvs) {
			memcpy(reinterpret_cast<uint8 *>(sprite->faceUvs) + uvOffset, reinterpret_cast<uint8 *>(source->faceUvs) + uvOffset, 24);
		}

		faceOffset += 6;
		uvOffset += 24;
	}

	sprite->position->x = source->position->x;
	sprite->position->y = source->position->y;
	sprite->position->z = source->position->z;
	memcpy(sprite->rotation, source->rotation, sizeof(E3d::Matrix3));

	for (int i = 0; i < groups; i++) {
		uint32 firstFace;
		int faceCountOut;
		E3d::MeshGroup *group = source->getSubMesh(i, &firstFace, &faceCountOut);

		sprite->setSubMesh(i, group->materialName, firstFace, faceCountOut);
	}

	delete source;

	return sprite;
}

BodyHandle *Scene::createSprite(const char *name, int vertices, int triangles, int groups) {
	E3d::Mesh *result = g_engine->lucifer->api->createMesh(e3dScene, name, vertices, triangles, groups);

	if (result) {
		return wrapBody(name);
	}

	return nullptr;
}

int Scene::getBodySizes(const char *meshName, int *vertices, int *triangles, int *groups) {
	E3d::ObjectNode *node = e3dScene->meshes.head;

	if (!node) {
		return 0;
	}

	while (scumm_stricmp(meshName, node->name) != 0) {
		node = node->nextLink;

		if (!node) {
			return 0;
		}
	}

	E3d::Mesh *mesh = static_cast<E3d::Mesh *>(node);

	if (vertices) {
		*vertices = mesh->vertexCount;
	}

	if (triangles) {
		*triangles = mesh->faceCount;
	}

	if (groups) {
		*groups = mesh->groupCount;
	}

	return 1;
}

BodyHandle *Scene::wrapBody(const char *meshName) {
	E3d::ObjectNode *node = e3dScene->meshes.head;

	if (!node) {
		return nullptr;
	}

	while (scumm_stricmp(meshName, node->name) != 0) {
		node = node->nextLink;

		if (!node) {
			return nullptr;
		}
	}

	E3d::Mesh *mesh = static_cast<E3d::Mesh *>(node);

	entities.beginIterate(0, 0);

	Entity *entity = entities.next();

	while (entity && entity->getChildPayload(meshName) != mesh) {
		entity = entities.next();
	}

	if (!entity) {
		E3d::Body *body = g_engine->lucifer->api->createBody(e3dScene, mesh);

		entity = new Entity(body, &entities);
		entities.addNoCheck(entity);
		show(entity, 0);
	}

	return new BodyHandle(e3dScene, mesh, entity);
}

Lucifer::Lucifer(ZeroComicoEngine *owner) {
	scriptPath[0] = 0;
	engineDllPath[0] = 0;
	targetFrameRate = 0.0f;
	api = nullptr;
	engine = owner;
	luciferVerboseLogFlag = 0;
	luciferLogsEnabled = 0;
	startScriptText = nullptr;
	engineVersionText[0] = 0;
	displayDeviceList = nullptr;
	displayDeviceCount = 0;
	displayObject = nullptr;
	renderContext = nullptr;
	displayOpened = 0;
	enabled3D = 1;
	timeScale = -1.0f;
	lastRunningTimeScale = 70.0f;
	keyboardState = nullptr;
	debugKeyCallback = nullptr;
	displayWidth = 0;
	displayHeight = 0;
	displayPitch = 0;
	displayBytesPerPixel = 0;
	memset(&displayFormat, 0, sizeof(displayFormat));
	lastCharacter = 0;
	showFps = 0;
	showPressedKeys = 0;
	showVersion = 0;
	framesPerSecond = 0.0f;
	screenshotCounter = 0;
	currentScene = nullptr;
	currentSceneCameraBody = nullptr;
	currentSceneCameraEntity = nullptr;
	pumpEventsFlag = 0;
	layerListHead = nullptr;
	layerListTail = nullptr;
	layerListCount = 0;
	layerListUnused = 0;
	layerListSortedArray = nullptr;
}

int Lucifer::loadEngine() {
	Common::strlcpy(scriptPath, " ", sizeof(scriptPath));
	luciferVerboseLogFlag = 0;
	luciferLogsEnabled = 0;
	Common::strlcpy(engineDllPath, "japotek3d.dll", sizeof(engineDllPath));
	startScriptText = scriptPath;
	targetFrameRate = 70.0f;
	engine->frameTiming->calibrateCpuFrequency();
	readConfig("lucifer.cfg", 0);
	readConfig("c:\\lucifer.cfg", 0);
	engine->frameTiming->setTargetRate(targetFrameRate);
	api->begin(nullptr);
	Common::strlcpy(engineVersionText, api->init(nullptr), sizeof(engineVersionText));
	displayDeviceList = api->getDeviceList(&displayDeviceCount);
	engine->debugLog->setDebugEnabled(luciferLogsEnabled);
	engine->debugLog->setErrorEnabled(luciferLogsEnabled);
	engine->debugLog->setWarningEnabled(luciferLogsEnabled);

	return api->setVerbose(luciferVerboseLogFlag);
}

int Lucifer::readConfig(const char *text, int fromMemory) {
	TextStream stream(engine->textContext);
	char token[TextStream::kTokenBufferSize];

	if (fromMemory) {
		stream.openMemory(text, -1);
	} else if (!stream.openFile(text)) {
		return 0;
	}

	while (stream.getToken(0, token) >= 0) {
		if (scumm_stricmp(token, "rundll:") == 0) {
			if (stream.getToken(0, token) >= 0) {
				Common::strlcpy(engineDllPath, token, sizeof(engineDllPath));
			}
		} else if (scumm_stricmp(token, "script:") == 0) {
			if (stream.getToken(0, token) >= 0) {
				Common::strlcpy(scriptPath, token, sizeof(scriptPath));
			}
		} else if (scumm_stricmp(token, "logs") == 0) {
			luciferLogsEnabled = 1;
		} else if (scumm_stricmp(token, "nologs") == 0) {
			luciferLogsEnabled = 0;
		} else if (scumm_stricmp(token, "extralogs") == 0) {
			luciferVerboseLogFlag = 1;
		} else if (scumm_stricmp(token, "noextralogs") == 0) {
			luciferVerboseLogFlag = 0;
		} else if (scumm_stricmp(token, "fps:") == 0) {
			stream.readFloat(&targetFrameRate, 0);
		} else if (scumm_stricmp(token, "end.") == 0) {
			break;
		}
	}

	stream.close();

	return 1;
}

int Lucifer::setProgressCounter(int *counter) {
	return api->setProgressCounter(counter);
}

int Lucifer::setLogFlags(int flags) {
	api->setLogFlags(flags);
	engine->debugLog->setDebugEnabled(flags);
	engine->debugLog->setErrorEnabled(flags);

	return engine->debugLog->setWarningEnabled(flags);
}

void Lucifer::setTimeScale(float scale) {
	engine->frameTiming->setTargetRate(scale);
	timeScale = scale;

	if (scale == 0.0f) {
		engine->frameTiming->timeFrozenFlag = 1;
	} else {
		engine->frameTiming->timeFrozenFlag = 0;
		lastRunningTimeScale = scale;
	}
}

int Lucifer::readKeyboard(uint8 *buffer) {
	int result = api->readKeyboard(buffer) ? 1 : 0;

	if (buffer[54] && buffer[38] && buffer[42]) {
		bool secondKeyUp = buffer[2] == 0;

		buffer[38] = 0;
		buffer[54] = 0;

		if (!secondKeyUp) {
			buffer[2] = 0;
			showFps ^= 1;
		}

		if (buffer[3]) {
			buffer[3] = 0;
			showPressedKeys ^= 1;
		}

		if (buffer[4]) {
			buffer[4] = 0;
			showVersion ^= 1;
		}

		if (buffer[6]) {
			buffer[6] = 0;

			float savedScale = lastRunningTimeScale;

			setTimeScale(0.0f);

			if (debugKeyCallback) {
				debugKeyCallback();
			}

			setTimeScale(savedScale);
		}
	}

	keyboardState = buffer;

	return result;
}

int Lucifer::anyKeyDown(uint8 *buffer) {
	uint8 localState[256];
	uint8 *state = buffer;

	if (!state) {
		if (!keyboardState) {
			readKeyboard(localState);
			keyboardState = nullptr;
			state = localState;
		} else {
			state = keyboardState;
		}
	}

	int result = 0;

	for (int i = 0; i < 64; i++) {
		result += (int)(READ_LE_UINT32(state + 4 * i) & 0x80808080);
	}

	return result;
}

int Lucifer::getLastChar() {
	return lastCharacter;
}

int Lucifer::setDataRoot(const char *path) {
	api->paths.setBasePath(path);
	api->setDataRoot(path);

	return 1;
}

int Lucifer::changeDirectory(const char *path) {
	api->paths.changeDirectory(path);

	return 1;
}

int Lucifer::setQuitCallback(void (*callback)()) {
	return api->setQuitCallback(callback);
}

E3d::DeviceRecord *Lucifer::getDisplaySize(int *count) {
	*count = displayDeviceCount;

	return displayDeviceList;
}

int Lucifer::openDisplayFromList(int deviceIndex, int modeIndex, int unused) {
	int width;
	int height;
	int bits;

	renderContext = api->selectDevice(deviceIndex);
	sscanf(displayDeviceList[deviceIndex].modeStrings[modeIndex], "%d %d %d", &width, &height, &bits);
	engine->debugLog->logError("Lucifer: opening %dx%dx%d display", width, height, bits);
	displayObject = api->open(width, height, bits, nullptr);

	if (displayObject) {
		displayObject->clear();
		displayObject->present(0);
		displayObject->clear();
		displayObject->present(0);
		renderContext->setState(6, 0, 0, 0, 0);
		displayOpened = 1;
		displayWidth = displayObject->width;
		displayHeight = displayObject->height;
		displayPitch = displayObject->pitch;
		displayFormat = displayObject->format;
		displayBytesPerPixel = displayObject->format.bytesPerPixel;

		return 1;
	}

	return 0;
}

int Lucifer::openDisplay(int deviceIndex, int width, int height, int bits) {
	renderContext = api->selectDevice(deviceIndex);
	displayObject = api->open(width, height, bits, nullptr);

	if (displayObject) {
		displayObject->clear();
		displayObject->present(0);
		displayObject->clear();
		displayObject->present(0);
		renderContext->setState(6, 0, 0, 0, 0);
		displayOpened = 1;
		displayWidth = displayObject->width;
		displayHeight = displayObject->height;

		return 1;
	}

	return 0;
}

int Lucifer::resizeDisplay(int width, int height) {
	if (!displayOpened || !api->resizeDisplay(width, height)) {
		return 0;
	}

	displayObject->clear();
	displayObject->present(0);
	displayObject->clear();
	displayObject->present(0);
	displayWidth = displayObject->width;
	displayHeight = displayObject->height;

	for (LayerListNode *node = layerListHead; node; node = node->next) {
		if (node->layer) {
			node->layer->refreshSize();
		}
	}

	if (currentScene) {
		currentScene->setViewport(0.0f, 0.0f, 100.0f, 100.0f);
	}

	return 1;
}

int Lucifer::closeDisplay() {
	Scene *scene = currentScene;

	if (scene) {
		delete scene;
		currentScene = nullptr;
	}

	int result = displayOpened;

	if (displayOpened) {
		api->shutdownScenes();
		api->closeDisplay();
		displayOpened = 0;
		writeReport("c:\\work_code\\debug\\close_lucifer_report.txt");
	}

	return result;
}

int Lucifer::pollInput(int *lastCharCode, int *lastKeyCode, int *mouseX, int *mouseY, int *buttonLeft, int *buttonRight) {
	api->getMousePosition(mouseX, mouseY);
	api->getMouseButtons(buttonLeft, buttonRight);

	int result = api->pollInput(lastCharCode, lastKeyCode) ? 1 : 0;

	if (pumpEventsFlag) {
		return api->pollMessage();
	}

	return result;
}

int Lucifer::pumpEvents() {
	Common::Event event;

	while (g_system->getEventManager()->pollEvent(event)) {
		api->dispatchEvent(event);
	}

	return api->isRunning();
}

int Lucifer::presentDisplay() {
	return api->presentDisplay();
}

void Lucifer::beginFrame(int timeFrozen) {
	if (renderContext) {
		engine->frameTiming->timeFrozenFlag = timeFrozen;
		api->beginFrame(renderContext);
		engine->frameTiming->frameDelta = engine->frameTiming->getFrameDelta();
	}
}

void Lucifer::stepSceneTimed(E3d::StepCallback callback0, int argument0, E3d::StepCallback callback1, int argument1, E3d::StepCallback callback2, int argument2, E3d::StepCallback callback3, int argument3) {
	E3d::StepCallbacks callbacks;

	callbacks.function[1] = callback0;
	callbacks.argument[1] = argument0;
	callbacks.function[3] = callback1;
	callbacks.argument[3] = argument1;
	callbacks.function[0] = callback2;
	callbacks.argument[0] = argument2;
	callbacks.function[2] = callback3;
	callbacks.argument[2] = argument3;

	if ((engine->frameTiming->timeFrozenFlag & 1) != 0) {
		engine->frameTiming->frameDelta = 1.0;
	}

	Scene *scene = currentScene;

	scene->e3dScene->activeMeshList = &scene->shownBodies;
	scene->e3dScene->activeBodyList = &scene->shownObjects;

	float time = (float)engine->frameTiming->frameDelta;

	api->stepSceneTimed(scene->e3dScene, &callbacks, time);

	if (showFps) {
		framesPerSecond = (float)engine->frameTiming->getFramesPerSecond();
	}
}

int Lucifer::prepareView(Scene *scene) {
	scene->e3dScene->activeMeshList = &scene->shownBodies;
	scene->e3dScene->activeBodyList = &scene->shownObjects;

	return api->prepareView(scene->e3dScene);
}

int Lucifer::drawScene(Scene *scene) {
	return api->drawScene(scene->e3dScene);
}

int Lucifer::endScene() {
	if (renderContext) {
		return api->endScene(renderContext);
	}

	return 0;
}

int Lucifer::drawBackPixmaps(Scene *scene) {
	return api->drawBackPixmaps(scene->e3dScene);
}

int Lucifer::drawFrontPixmaps(Scene *scene) {
	return api->drawFrontPixmaps(scene->e3dScene);
}

int Lucifer::stepPhysics(Scene *scene) {
	return api->stepPhysics(scene->e3dScene, 0xFFFF);
}

int Lucifer::renderFrame() {
	Scene *scene = currentScene;

	scene->e3dScene->activeMeshList = &scene->shownBodies;
	scene->e3dScene->activeBodyList = &scene->shownObjects;
	api->renderFrame(scene->e3dScene);

	if (renderContext) {
		return api->endScene(renderContext);
	}

	return 0;
}

int Lucifer::endFrame() {
	engine->textOverlay->setupDraw(0, -1);

	if (showVersion) {
		engine->textOverlay->drawText(2.0f, 1.0f, 0xFF0000, "Ver: %s", engineVersionText);
	}

	if (showFps) {
		engine->textOverlay->drawText(2.0f, 30.0f, 0xFF0000, "FPS: %2.2f", (double)framesPerSecond);
	}

	if (showPressedKeys && keyboardState) {
		float lineY = 35.0f;

		for (int i = 0; i < 256; i++) {
			if ((int8)keyboardState[i] < 0) {
				lineY = lineY + 5.0f;
				engine->textOverlay->drawText(0.0f, lineY, 0xFF0000, "key %d", i);
			}
		}
	}

	engine->textOverlay->drawLogLines();

	if (renderContext) {
		return api->endFrame(renderContext);
	}

	return 0;
}

int Lucifer::saveScreenshotNumbered(const char *name, int number) {
	char baseName[256];
	char fileName[256];

	Common::strlcpy(baseName, api->paths.replaceExtension(name, nullptr), sizeof(baseName));

	if (number >= 0) {
		screenshotCounter = number;
	}

	snprintf(fileName, sizeof(fileName), "%s_%04d.tga", baseName, screenshotCounter);

	uint8 *pixels = displayObject->lock(1);

	if (!E3d::ImageLoader::saveTga(api, fileName, displayObject->width, displayObject->height, &displayObject->format, pixels, displayObject->pitch, 24)) {
		engine->debugLog->fatalError("Error writing image %s", fileName);
	}

	int result = displayObject->unlock(0);

	++screenshotCounter;

	return result;
}

int Lucifer::setCharHook(void (*hook)(int *character)) {
	api->setCharHook(hook);

	return 1;
}

void Lucifer::writeReport(const char *path) {
}

} // End of namespace ZeroComico

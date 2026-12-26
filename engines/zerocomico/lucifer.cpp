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

static const int kEntityKindCamera = 1;
static const int kEntityKindLight = 2;
static const int kEntityKindMesh = 3;
static const int kEntityKindTarget = 4;

static const uint32 kMeshFlagSkinBone = 0x20000;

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
	_x = newX;
	_y = newY;
}

Point2::Point2() {
	_x = 0.0;
	_y = 0.0;
}

Segment2::Segment2(Point2 *first, Point2 *second) {
	_start._x = first->_x;
	_start._y = first->_y;
	_end = *second;
	_normal._x = 0.0;
	_normal._y = 0.0;
}

Segment2::Segment2(Segment2 *other) {
	*this = *other;
}

Segment2::Segment2() {
	_normal._x = 0.0;
	_normal._y = 0.0;
}

void Segment2::computeNormal() {
	_normal._x = (float)(_end._y - _start._y);
	_normal._y = (float)(_start._x - _end._x);

	float normalXSquared = (float)(_normal._x * _normal._x);
	float normalYSquared = (float)(_normal._y * _normal._y);
	double magnitude = sqrtf(normalXSquared + normalYSquared);

	if (magnitude != 0.0) {
		double scaleFactor = (float)(1000.0 / magnitude);

		_normal._x = (float)(scaleFactor * _normal._x);
		_normal._y = (float)(scaleFactor * _normal._y);
	}
}

Point2 *Segment2::pointAt(Point2 *result, double parameter) {
	float offsetY = (float)(_end._y - _start._y);
	float scaledY = (float)(offsetY * parameter);
	float offsetX = (float)(_end._x - _start._x);
	float scaledX = (float)(offsetX * parameter);
	Point2 point((float)(scaledX + _start._x), (float)(scaledY + _start._y));

	*result = point;

	return result;
}

double Segment2::length() {
	double deltaX = (float)(_end._x - _start._x);
	double deltaY = (float)(_end._y - _start._y);
	float squaredX = (float)(deltaX * deltaX);
	float squaredY = (float)(deltaY * deltaY);

	return sqrtf(squaredX + squaredY);
}

double Segment2::intersectParam(Segment2 *other, int *parallelFree, int *ahead, double epsilon) {
	double lengthX = (float)(_end._x - _start._x);
	double lengthY = (float)(_end._y - _start._y);
	double deltaX = (float)(_start._x - other->_start._x);
	double deltaY = (float)(_start._y - other->_start._y);
	float lengthXDot = (float)(lengthX * other->_normal._x);
	float lengthYDot = (float)(lengthY * other->_normal._y);
	double denominator = -(float)(lengthXDot + lengthYDot);

	*parallelFree = fabs(denominator) > epsilon;

	float deltaXDot = (float)(deltaX * other->_normal._x);
	float deltaYDot = (float)(deltaY * other->_normal._y);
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
	double offsetX = (float)(point->_x - _start._x);
	double offsetY = (float)(point->_y - _start._y);
	float distanceX = (float)(offsetX * _normal._x);
	float distanceY = (float)(offsetY * _normal._y);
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
	int first = classifyPoint(&other->_start, epsilon);
	int second = classifyPoint(&other->_end, epsilon);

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
			point._x = strtod(word, nullptr);
		}

		if (WordReader::readWord(stream, word, sizeof(word))) {
			point._y = strtod(word, nullptr);
		}

		polygon->push_back(point);
	}

	return 0;
}

Vec3::Vec3() {
	_x = 0.0f;
	_y = 0.0f;
	_z = 0.0f;
}

Vec3::Vec3(float newX, float newY, float newZ) {
	_x = newX;
	_y = newY;
	_z = newZ;
}

Vec3 *Vec3::normalize(Vec3 *result, const Vec3 *source) {
	float magnitude = (float)length(source);
	Vec3 zero(0.0f, 0.0f, 0.0f);

	if (magnitude == 0.0f) {
		*result = zero;
	} else {
		float inverseMagnitude = 1.0f / magnitude;
		Vec3 scaled;

		scale(&scaled, source, inverseMagnitude);
		*result = scaled;
	}

	return result;
}

Vec3 *Vec3::scale(Vec3 *result, const Vec3 *source, float factor) {
	float newZ = factor * source->_z;
	float newY = factor * source->_y;
	float newX = factor * source->_x;

	*result = Vec3(newX, newY, newZ);

	return result;
}

double Vec3::length(const Vec3 *vector) {
	float squared = lengthSquared(vector);

	if (squared == 0.0f) {
		return 0.0;
	}

	return sqrtf(squared);
}

float Vec3::lengthSquared(const Vec3 *vector) {
	return vector->_x * vector->_x + vector->_y * vector->_y + vector->_z * vector->_z;
}

float Vec3::dot(const Vec3 *first, const Vec3 *second) {
	return first->_x * second->_x + first->_y * second->_y + first->_z * second->_z;
}

Vec3 *Vec3::subtract(Vec3 *result, const Vec3 *minuend, const Vec3 *subtrahend) {
	float newZ = minuend->_z - subtrahend->_z;
	float newY = minuend->_y - subtrahend->_y;
	float newX = minuend->_x - subtrahend->_x;

	*result = Vec3(newX, newY, newZ);

	return result;
}

Vec3 *Vec3::scale(Vec3 *result, float factor, const Vec3 *source) {
	float newZ = factor * source->_z;
	float newY = factor * source->_y;
	float newX = factor * source->_x;

	*result = Vec3(newX, newY, newZ);

	return result;
}

char *Vec3::toString() {
	char *buffer = g_engine->_vec3TextBuffer;

	snprintf(buffer, sizeof(g_engine->_vec3TextBuffer), "%.4f,%.4f,%.4f", (double)_x, (double)_y, (double)_z);

	return buffer;
}

Vec3 *Vec3::addAssign(Vec3 *other) {
	_x = _x + other->_x;
	_y = _y + other->_y;
	_z = _z + other->_z;

	return this;
}

Vec3 *Vec3::add(Vec3 *result, Vec3 *first, Vec3 *second) {
	float newZ = first->_z + second->_z;
	float newY = first->_y + second->_y;
	float newX = first->_x + second->_x;

	*result = Vec3(newX, newY, newZ);

	return result;
}

Vec3 *Vec3::cross(Vec3 *result, Vec3 *first, Vec3 *second) {
	float newZ = first->_x * second->_y - first->_y * second->_x;
	float newY = first->_z * second->_x - first->_x * second->_z;
	float newX = first->_y * second->_z - first->_z * second->_y;

	*result = Vec3(newX, newY, newZ);

	return result;
}

float Vec3::distance(Vec3 *first, Vec3 *second) {
	Vec3 difference;

	subtract(&difference, second, first);

	return (float)length(&difference);
}

Vec3 *Vec3::divideAssign(float divisor) {
	_x = _x / divisor;
	_y = _y / divisor;
	_z = _z / divisor;

	return this;
}

int Vec3::equals(float *other) {
	return other[0] == _x && other[1] == _y && other[2] == _z;
}

float *Vec3::multiplyComponents(float *factors) {
	_x = _x * factors[0];
	_y = _y * factors[1];
	_z = _z * factors[2];

	return &_x;
}

float *Vec3::divide(float *result, const float *source, float divisor) {
	float newZ = source[2] / divisor;
	float newY = source[1] / divisor;
	float newX = source[0] / divisor;

	*reinterpret_cast<Vec3 *>(result) = Vec3(newX, newY, newZ);

	return result;
}

double Vec3::length() {
	float squared = _x * _x + _y * _y + _z * _z;

	if (squared == 0.0f) {
		return 0.0;
	}

	return sqrtf(squared);
}

float *Vec3::subtract(Vec3 *result, Vec3 *other) {
	float newX = _x - other->_x;
	float newY = _y - other->_y;
	float newZ = _z - other->_z;

	result->_x = newX;
	result->_y = newY;
	result->_z = newZ;

	return &result->_x;
}

float *Vec3::transform(Vec3 *result, Matrix3 *matrix) {
	float newX = matrix->_m[2] * _z + matrix->_m[1] * _y + matrix->_m[0] * _x;
	float newY = matrix->_m[5] * _z + matrix->_m[3] * _x + matrix->_m[4] * _y;
	float newZ = matrix->_m[8] * _z + matrix->_m[6] * _x + matrix->_m[7] * _y;

	result->_x = newX;
	result->_y = newY;
	result->_z = newZ;

	return &result->_x;
}

float *Vec3::cross(Vec3 *result, Vec3 *other) {
	float newX = _y * other->_z - _z * other->_y;
	float newY = _z * other->_x - _x * other->_z;
	float newZ = _x * other->_y - _y * other->_x;

	result->_x = newX;
	result->_y = newY;
	result->_z = newZ;

	return &result->_x;
}

double Vec3::dot(Vec3 *other) {
	return other->_z * _z + other->_y * _y + other->_x * _x;
}

float *Vec3::normalizeSnapped(Vec3 *result) {
	float squared = _x * _x + _y * _y + _z * _z;
	float inverse;

	if (squared == 0.0f) {
		inverse = 0.0f;
	} else {
		inverse = sqrtf(squared);

		if (inverse > 0.0f) {
			inverse = 1.0f / inverse;
		}
	}

	float newX = inverse * _x;
	float newY = inverse * _y;
	float newZ = inverse * _z;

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

	result->_x = newX;
	result->_y = newY;
	result->_z = newZ;

	return &result->_x;
}

float *Vec3::transformByRows(Matrix3 *matrix, Vec3 *result) {
	result->_x = matrix->_m[2] * _z + matrix->_m[1] * _y + matrix->_m[0] * _x;
	result->_y = matrix->_m[5] * _z + matrix->_m[3] * _x + matrix->_m[4] * _y;
	result->_z = matrix->_m[8] * _z + matrix->_m[6] * _x + matrix->_m[7] * _y;

	return matrix->_m;
}

Vec3 *Matrix3::transform(Vec3 *result, const Vec3 *source) {
	Vec3 transformed;

	transformed._x = Vec3::dot(source, reinterpret_cast<const Vec3 *>(&_m[0]));
	transformed._y = Vec3::dot(source, reinterpret_cast<const Vec3 *>(&_m[3]));
	transformed._z = Vec3::dot(source, reinterpret_cast<const Vec3 *>(&_m[6]));
	*result = transformed;

	return result;
}

int Matrix3::fromEuler(float angleX, float angleY, float angleZ) {
	double sinX = sin((double)angleX);
	float cosX = (float)cos((double)angleX);
	double sinY = sin((double)angleY);
	float cosY = (float)cos((double)angleY);
	double sinZ = sin((double)angleZ);
	float cosZ = (float)cos((double)angleZ);
	float sinZsinY = (float)(sinZ * sinY);
	float sinZcosY = (float)(sinZ * cosY);
	float cosZcosY = cosZ * cosY;

	_m[0] = (float)((float)(sinZsinY * sinX) + cosZcosY);
	_m[1] = (float)((float)((float)(sinY * sinX) * cosZ) - sinZcosY);
	_m[2] = (float)(sinY * cosX);
	_m[3] = (float)(sinZ * cosX);
	_m[4] = (float)(cosZ * cosX);
	_m[5] = (float)-sinX;
	_m[6] = (float)((float)(sinZcosY * sinX) - (float)(cosZ * sinY));
	_m[7] = (float)((float)(cosZcosY * sinX) + sinZsinY);
	_m[8] = cosY * cosX;

	return 0;
}

int Matrix3::multiply(Matrix3 *first, Matrix3 *second) {
	float product[9];

	product[0] = first->_m[0] * second->_m[0] + first->_m[1] * second->_m[3] + second->_m[6] * first->_m[2];
	product[1] = first->_m[1] * second->_m[4] + second->_m[7] * first->_m[2] + second->_m[1] * first->_m[0];
	product[2] = second->_m[8] * first->_m[2] + first->_m[1] * second->_m[5] + second->_m[2] * first->_m[0];
	product[3] = first->_m[3] * second->_m[0] + second->_m[6] * first->_m[5] + first->_m[4] * second->_m[3];
	product[4] = second->_m[7] * first->_m[5] + second->_m[4] * first->_m[4] + second->_m[1] * first->_m[3];
	product[5] = second->_m[8] * first->_m[5] + second->_m[5] * first->_m[4] + second->_m[2] * first->_m[3];
	product[6] = first->_m[7] * second->_m[3] + first->_m[8] * second->_m[6] + second->_m[0] * first->_m[6];
	product[7] = first->_m[8] * second->_m[7] + first->_m[7] * second->_m[4] + second->_m[1] * first->_m[6];
	product[8] = second->_m[2] * first->_m[6] + first->_m[8] * second->_m[8] + first->_m[7] * second->_m[5];
	memcpy(_m, product, sizeof(_m));

	return 0;
}

int Matrix3::setDiagonal(float scaleX, float scaleY, float scaleZ) {
	memset(_m, 0, sizeof(_m));
	_m[0] = scaleX;
	_m[4] = scaleY;
	_m[8] = scaleZ;

	return 0;
}

int Matrix3::transposeFrom(Matrix3 *source) {
	float copy[9];

	memcpy(copy, source->_m, sizeof(copy));
	_m[0] = copy[0];
	_m[4] = copy[4];
	_m[8] = copy[8];
	_m[1] = copy[3];
	_m[3] = copy[1];
	_m[2] = copy[6];
	_m[6] = copy[2];
	_m[5] = copy[7];
	_m[7] = copy[5];

	return 0;
}

void *Matrix3::getIdentity(void *destination) {
	Vec3 scratch;
	float *rowResult = reinterpret_cast<Vec3 *>(&_m[0])->normalizeSnapped(&scratch);
	float *output = static_cast<float *>(destination);

	output[0] = rowResult[0];
	output[1] = rowResult[1];
	output[2] = rowResult[2];
	rowResult = reinterpret_cast<Vec3 *>(&_m[3])->normalizeSnapped(&scratch);
	output[3] = rowResult[0];
	output[4] = rowResult[1];
	output[5] = rowResult[2];
	rowResult = reinterpret_cast<Vec3 *>(&_m[6])->normalizeSnapped(&scratch);
	output[6] = rowResult[0];
	output[7] = rowResult[1];
	output[8] = rowResult[2];

	return rowResult;
}

float *Matrix3::multiplyTo(Matrix3 *destination, Matrix3 *other) {
	float product[9];

	product[0] = other->_m[3] * _m[1] + other->_m[0] * _m[0] + _m[2] * other->_m[6];
	product[1] = other->_m[4] * _m[1] + other->_m[7] * _m[2] + other->_m[1] * _m[0];
	product[2] = other->_m[8] * _m[2] + other->_m[2] * _m[0] + other->_m[5] * _m[1];
	product[3] = other->_m[3] * _m[4] + _m[3] * other->_m[0] + other->_m[6] * _m[5];
	product[4] = other->_m[7] * _m[5] + other->_m[4] * _m[4] + other->_m[1] * _m[3];
	product[5] = other->_m[8] * _m[5] + other->_m[5] * _m[4] + other->_m[2] * _m[3];
	product[6] = _m[8] * other->_m[6] + _m[7] * other->_m[3] + other->_m[0] * _m[6];
	product[7] = _m[8] * other->_m[7] + _m[7] * other->_m[4] + other->_m[1] * _m[6];
	product[8] = other->_m[2] * _m[6] + _m[8] * other->_m[8] + _m[7] * other->_m[5];
	memcpy(destination->_m, product, sizeof(destination->_m));

	return destination->_m;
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

int Matrix3::fromEulerXYZ(float angleX, float angleY, float angleZ) {
	double sinX = sin((double)angleX);
	float cosX = (float)cos((double)angleX);
	double sinY = sin((double)angleY);
	float cosY = (float)cos((double)angleY);
	double sinZ = sin((double)angleZ);
	float cosZ = (float)cos((double)angleZ);
	float sinZsinY = (float)(sinZ * sinY);
	float sinZcosY = (float)(sinZ * cosY);
	float cosZcosY = cosZ * cosY;

	_m[0] = (float)((float)(sinZsinY * sinX) + cosZcosY);
	_m[1] = (float)((float)((float)(sinY * sinX) * cosZ) - sinZcosY);
	_m[2] = (float)(sinY * cosX);
	_m[3] = (float)(sinZ * cosX);
	_m[4] = (float)(cosZ * cosX);
	_m[5] = (float)-sinX;
	_m[6] = (float)((float)(sinZcosY * sinX) - (float)(cosZ * sinY));
	_m[7] = (float)((float)(cosZcosY * sinX) + sinZsinY);
	_m[8] = cosY * cosX;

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

	_m[0] = squareX + cosine - squareX * cosine;
	_m[1] = sineZ + scaledXY;
	_m[2] = scaledXZ - sineY;
	_m[3] = scaledXY - sineZ;
	_m[4] = squareY + cosine - squareY * cosine;
	_m[5] = sineX + scaledYZ;
	_m[6] = sineY + scaledXZ;
	_m[7] = scaledYZ - sineX;
	_m[8] = squareZ + cosine - squareZ * cosine;

	return 0;
}

Entity::Entity(E3d::Body *body, EntitySet *set, ZeroComicoEngine *engine) {
	_engine = engine;
	_flags = 0;
	_kind = 0;
	_frameCallbackData = nullptr;
	_lookAtFlagMask = 0;
	_entitySet = set;
	_frameCallbackStart = nullptr;
	_frameCallbackStep = nullptr;
	_frameCallbackEnd = nullptr;
	_lookAt = nullptr;
	_animTable = nullptr;
	_film = nullptr;
	_saveIndex = 0;
	_cutFlags = 0;
	_dllObject = nullptr;
	_firstChild = nullptr;

	if (!body) {
		return;
	}

	_dllObject = body;
	body->_shown = 0;
	_firstChild = static_cast<E3d::BodyPart *>(_dllObject->_parts.head);

	if (!_firstChild) {
		warning("Entity::Entity(): body '%s' has no part", body->_name);

		return;
	}

	int tag = _firstChild->_kindTag;

	if (tag == E3d::kTagCamera) {
		_kind = kEntityKindCamera;

		return;
	}

	if (tag == E3d::kTagLight) {
		_kind = kEntityKindLight;

		return;
	}

	if (tag == E3d::kTagMesh || tag == E3d::kTagDummyPart) {
		_kind = kEntityKindMesh;

		if (_firstChild->_object && (static_cast<E3d::Mesh *>(_firstChild->_object)->_flags & 0x10000) != 0) {
			_flags |= 0x40;
		}

		if (tag == E3d::kTagDummyPart) {
			_flags |= 0x80;
		}

		return;
	}

	if (tag == E3d::kTagTargetPart) {
		_kind = kEntityKindTarget;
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
	if (_animTable && (_flags & 0x200) != 0) {
		delete[] _animTable;
		_animTable = nullptr;
	}

	if (_lookAt) {
		delete _lookAt;
		_lookAt = nullptr;
	}
}

char *Entity::getName() {
	return _dllObject->_name;
}

void Entity::getVector(Vec3 *out, int mode) {
	if (_kind == kEntityKindCamera) {
		E3d::Camera *camera = static_cast<E3d::Camera *>(_firstChild->_object);

		switch (mode) {
		case 0:
			out->_x = camera->_source._x;
			out->_y = camera->_source._y;
			out->_z = camera->_source._z;
			break;

		case 1:
			out->_x = camera->_target._x;
			out->_y = camera->_target._y;
			out->_z = camera->_target._z;
			break;

		case 5:
			out->_x = camera->_fogStart;
			out->_z = 0.0f;
			out->_y = camera->_fogEnd;
			break;

		case 7:
			out->_x = camera->_fov;
			out->_y = 0.0f;
			out->_z = 0.0f;
			break;

		case 9:
			out->_x = camera->_fogColor._r;
			out->_y = camera->_fogColor._g;
			out->_z = camera->_fogColor._b;
			break;

		default:
			break;
		}
	} else if (_kind == kEntityKindLight) {
		E3d::Light *light = static_cast<E3d::Light *>(_firstChild->_object);

		if (mode) {
			out->_x = light->_view._target._x;
			out->_y = light->_view._target._y;
			out->_z = light->_view._target._z;
		} else {
			out->_x = light->_view._source._x;
			out->_y = light->_view._source._y;
			out->_z = light->_view._source._z;
		}

		switch (mode) {
		case 0:
			out->_x = light->_view._source._x;
			out->_y = light->_view._source._y;
			out->_z = light->_view._source._z;
			break;

		case 1:
			out->_x = light->_view._target._x;
			out->_y = light->_view._target._y;
			out->_z = light->_view._target._z;
			break;

		case 2:
			out->_x = light->_color._r;
			out->_y = light->_color._g;
			out->_z = light->_color._b;
			break;

		case 3:
		case 7:
			out->_y = 0.0f;
			out->_x = light->_falloff;
			out->_z = 0.0f;
			break;

		case 4:
			out->_y = 0.0f;
			out->_x = light->_hotspot;
			out->_z = 0.0f;
			break;

		case 5:
			out->_z = 0.0f;
			out->_x = light->_nearRange;
			out->_y = light->_farRange;
			break;

		case 6:
			if (light->_litmapMaterial) {
				out->_x = light->_litmapMaterial->_diffuse._r;
				out->_y = light->_litmapMaterial->_diffuse._g;
				out->_z = light->_litmapMaterial->_diffuse._b;
			}

			break;

		default:
			break;
		}
	} else if (_kind == kEntityKindMesh) {
		if (mode == 0) {
			if ((_dllObject->_flags & 0x10) != 0) {
				out->_x = _dllObject->_position._x;
				out->_y = _dllObject->_position._y;
				out->_z = _dllObject->_position._z;
			} else if (_firstChild->_positionPointer) {
				out->_x = _firstChild->_positionPointer[0];
				out->_y = _firstChild->_positionPointer[1];
				out->_z = _firstChild->_positionPointer[2];
			} else {
				warning("Entity::getVector(): part '%s' has no position", _firstChild->_name);
			}
		} else if (mode == 8) {
			E3d::Mesh *mesh = static_cast<E3d::Mesh *>(_firstChild->_object);

			out->_x = mesh->_scaledCenter._x;
			out->_y = mesh->_scaledCenter._y;
			out->_z = mesh->_scaledCenter._z;
		}
	}
}

int Entity::setBodyParams(int what, float x0, float y0, float x1, float y1) {
	if (_kind == kEntityKindMesh) {
		E3d::Mesh *mesh = static_cast<E3d::Mesh *>(_firstChild->_object);

		if (what == 10) {
			E3d::MeshSprite *sprite = static_cast<E3d::MeshSprite *>(mesh->_attachment);

			if (sprite) {
				sprite->_uvRect[0] = x0;
				sprite->_uvRect[1] = y0;
				sprite->_uvRect[2] = x1;
				sprite->_uvRect[3] = y1;
			}
		}
	}

	return 0;
}

void Entity::setVectorRaw(float x, float y, float z, int mode) {
	if (_kind == kEntityKindCamera) {
		E3d::Camera *camera = static_cast<E3d::Camera *>(_firstChild->_object);

		switch (mode) {
		case 0:
			camera->_source._x = x;
			camera->_source._y = y;
			camera->_source._z = z;
			break;

		case 1:
			camera->_target._x = x;
			camera->_target._y = y;
			camera->_target._z = z;
			break;

		case 5:
			camera->_fogStart = x;
			camera->_fogEnd = y;
			break;

		case 7:
			camera->_fov = x;
			break;

		case 9:
			camera->_fogColor._r = x;
			camera->_fogColor._g = y;
			camera->_fogColor._b = z;
			break;

		default:
			break;
		}
	} else if (_kind == kEntityKindLight) {
		E3d::Light *light = static_cast<E3d::Light *>(_firstChild->_object);

		switch (mode) {
		case 0:
			light->_view._source._x = x;
			light->_view._source._y = y;
			light->_view._source._z = z;
			break;

		case 1:
			light->_view._target._x = x;
			light->_view._target._y = y;
			light->_view._target._z = z;
			break;

		case 2:
			light->_color._r = x;
			light->_color._g = y;
			light->_color._b = z;
			break;

		case 3:
			light->_falloff = x;
			break;

		case 4:
			light->_hotspot = x;
			break;

		case 5:
			light->_nearRange = x;
			light->_farRange = y;
			break;

		case 6:
			if (light->_litmapMaterial) {
				light->_litmapMaterial->_diffuse._r = x;
				light->_litmapMaterial->_diffuse._g = y;
				light->_litmapMaterial->_diffuse._b = z;
			}

			break;

		default:
			break;
		}
	} else if (_kind == kEntityKindMesh) {
		_dllObject->_position._x = x;
		_dllObject->_position._y = y;
		_dllObject->_position._z = z;
	}
}

void Entity::setVector(Vec3 *vector, int mode) {
	setVectorRaw(vector->_x, vector->_y, vector->_z, mode);
}

void Entity::setScaledVector(Vec3 *vector) {
	float factor = _dllObject->_scale._x;
	float newZ = factor * vector->_z;
	float newY = factor * vector->_y;
	float newX = factor * vector->_x;

	setVectorRaw(newX, newY, newZ, 0);
}

void Entity::rotate(int mode, float x, float y, float z, float angle) {
	Matrix3 *rotation = reinterpret_cast<Matrix3 *>(&_dllObject->_rotation);
	Matrix3 incremental;
	Matrix3 product;

	switch (mode) {
	case 0:
		incremental.fromAxisAngleRodrigues(x, y, z, angle);
		rotation->multiplyTo(&product, &incremental);
		memcpy(rotation->_m, product._m, sizeof(rotation->_m));
		break;

	case 1:
		rotation->fromAxisAngleRodrigues(x, y, z, angle);
		break;

	case 2:
		incremental.fromEulerXYZ(x, y, z);
		rotation->multiplyTo(&product, &incremental);
		memcpy(rotation->_m, product._m, sizeof(rotation->_m));
		break;

	case 3:
		rotation->fromEulerXYZ(x, y, z);
		break;

	default:
		break;
	}
}

void Entity::setMatrix(int mode, Matrix3 *matrix) {
	Matrix3 *rotation = reinterpret_cast<Matrix3 *>(&_dllObject->_rotation);
	Matrix3 product;

	switch (mode) {
	case 0:
	case 2:
		rotation->multiplyTo(&product, matrix);
		memcpy(rotation->_m, product._m, sizeof(rotation->_m));
		break;

	case 1:
	case 3:
		memcpy(rotation->_m, matrix->_m, sizeof(rotation->_m));
		break;

	default:
		break;
	}
}

void Entity::rotateByVector(int mode, Vec3 *axis, float angle) {
	rotate(mode, axis->_x, axis->_y, axis->_z, angle);
}

void Entity::getForwardVector(Vec3 *out) {
	Vec3 forward(0.0f, 0.0f, -1.0f);
	Vec3 transformed;

	forward.transform(&transformed, reinterpret_cast<Matrix3 *>(_firstChild->_matrixPointer));
	out->_x = transformed._x;
	out->_y = transformed._y;
	out->_z = transformed._z;
}

void Entity::getMatrix(Matrix3 *out) {
	if ((_dllObject->_flags & 0x10) != 0) {
		memcpy(out->_m, _dllObject->_rotation._m, sizeof(out->_m));
	} else {
		float identity[9];

		reinterpret_cast<Matrix3 *>(_firstChild->_matrixPointer)->getIdentity(identity);
		memcpy(out->_m, identity, sizeof(out->_m));
	}
}

void Entity::getChildVector(const char *childName, Vec3 *out) {
	E3d::ObjectNode *node = _dllObject->_parts.head;

	if (!node) {
		return;
	}

	while (scumm_stricmp(childName, node->_name) != 0) {
		node = node->_nextLink;

		if (!node) {
			return;
		}
	}

	E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

	if (part->_positionPointer) {
		out->_x = part->_positionPointer[0];
		out->_y = part->_positionPointer[1];
		out->_z = part->_positionPointer[2];
	}
}

int Entity::setChildFlags(const char *childName, int16 which, int enable) {
	E3d::ObjectNode *node = _dllObject->_parts.head;
	E3d::E3dApi *api = _engine->_lucifer->_api;

	if (!node) {
		return 0;
	}

	while (scumm_stricmp(childName, node->_name) != 0) {
		node = node->_nextLink;

		if (!node) {
			return 0;
		}
	}

	E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

	if ((which & 2) != 0 && part->_kindTag == E3d::kTagMesh) {
		E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->_object);

		if ((mesh->_flags & kMeshFlagSkinBone) != 0) {
			mesh = static_cast<E3d::SkinBone *>(mesh->_attachment)->_flesh;
		}

		if (enable) {
			api->setMeshFlags(mesh, 1);
		} else {
			api->clearMeshFlags(mesh, 1);
		}
	}

	if ((which & 0x100) != 0 && part->_kindTag == E3d::kTagMesh) {
		E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->_object);

		if ((mesh->_flags & kMeshFlagSkinBone) != 0) {
			mesh = static_cast<E3d::SkinBone *>(mesh->_attachment)->_flesh;
		}

		if (enable) {
			api->setMeshFlags(mesh, 0x20000000);
		} else {
			api->clearMeshFlags(mesh, 0x20000000);
		}
	}

	if ((which & 4) != 0 && part->_kindTag == E3d::kTagMesh) {
		E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->_object);

		if ((mesh->_flags & kMeshFlagSkinBone) != 0) {
			mesh = static_cast<E3d::SkinBone *>(mesh->_attachment)->_flesh;
		}

		if (enable) {
			api->setMeshFlags(mesh, 0x10000000);
		} else {
			api->clearMeshFlags(mesh, 0x10000000);
		}
	}

	return 1;
}

int Entity::setPosition(float x, float y, float z) {
	E3d::E3dApi *api = _engine->_lucifer->_api;

	_dllObject->_scale._x = x;
	_dllObject->_scale._y = y;
	_dllObject->_scale._z = z;

	return api->setBodyPosition(_dllObject, &_dllObject->_scale._x);
}

void Entity::getPosition(Vec3 *out) {
	float newX = _dllObject->_scale._x;
	float newY = _dllObject->_scale._y;
	float newZ = _dllObject->_scale._z;

	out->_x = newX;
	out->_y = newY;
	out->_z = newZ;
}

int Entity::getCurrentAnimIndex() {
	if (_dllObject->_currentAnimation) {
		return _dllObject->_currentAnimation->_index;
	}

	return 0;
}

int Entity::getAnimPosition(int *out) {
	if (out) {
		*out = (int)(int64)_dllObject->_time;
	}

	return _dllObject->_currentAnimationIndex;
}

int Entity::playAnimByName(const char *animName, int enable) {
	E3d::E3dApi *api = _engine->_lucifer->_api;

	api->playAnimation(_dllObject, animName, 0);

	if (enable != 0) {
		api->setFlags(_dllObject, 1);

		return 0;
	}

	api->clearFlags(_dllObject, 1);

	return 0;
}

int Entity::playAnim(int index, int enable) {
	E3d::E3dApi *api = _engine->_lucifer->_api;

	api->playAnimation(_dllObject, nullptr, index);

	if (enable != 0) {
		api->setFlags(_dllObject, 1);

		return 0;
	}

	api->clearFlags(_dllObject, 1);

	return 0;
}

int Entity::getAnimStatus() {
	uint32 bodyFlags = _dllObject->_flags;

	if ((bodyFlags & 1) != 0) {
		return 4;
	}

	return 2 - ((bodyFlags & 4) != 0);
}

int Entity::setStateFlag(int which, int enable) {
	E3d::E3dApi *api = _engine->_lucifer->_api;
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
		api->setFlags(_dllObject, mask);
	} else {
		api->clearFlags(_dllObject, mask);
	}

	return 0;
}

int Entity::findAnimIndex(const char *animName) {
	E3d::Animation *animation = _dllObject->_animationHead;
	int index = 0;

	if (!animation) {
		return -1;
	}

	while (scumm_stricmp(animName, animation->_name) != 0) {
		animation = static_cast<E3d::Animation *>(animation->_nextLink);
		index++;

		if (!animation) {
			return -1;
		}
	}

	return index;
}

int Entity::findSequenceIndex(const char *sequenceName) {
	E3d::Sequence *sequence = _dllObject->_sequenceHead;
	int index = 0;

	if (!sequence) {
		return -1;
	}

	while (scumm_stricmp(sequenceName, sequence->_name) != 0) {
		sequence = static_cast<E3d::Sequence *>(sequence->_nextLink);
		index++;

		if (!sequence) {
			return -1;
		}
	}

	return index;
}

int Entity::playSequence(int index, float *blend) {
	_engine->_lucifer->_api->queueSequence(_dllObject, nullptr, index, blend);

	return 1;
}

int Entity::startPathAnim(int index, float *points, int count) {
	return _engine->_lucifer->_api->runPathAnimation(_dllObject, index, points, count) ? 1 : 0;
}

int Entity::getAnimCount() {
	return _dllObject->_animationCount;
}

AnimTableEntry *Entity::buildAnimTable(AnimTableEntry *table, const char **names, int count) {
	AnimTableEntry *entries = table;
	int32 animationCount = _dllObject->_animationCount;

	if (!entries) {
		entries = _animTable;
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
			_engine->_debugLog->logError("num anims %d", namesCount);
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
		_flags |= 0x200;
	}

	AnimTableEntry *entry = entries;

	if (!names) {
		E3d::Animation *animation = _dllObject->_animationHead;
		int32 index = 0;

		while (animation && index < capacity) {
			entry->animation = animation;
			entry->index = index;
			entry->frameCount = animation->_frameCount;
			entry->distance = animation->_distance;
			entry->direction._x = animation->_direction._x;
			entry->direction._y = animation->_direction._y;
			entry->direction._z = animation->_direction._z;
			entry->startPosition._x = animation->_startPosition._x;
			entry->startPosition._y = animation->_startPosition._y;
			entry->startPosition._z = animation->_startPosition._z;

			Vec3 forward(0.0f, 0.0f, -1.0f);
			Vec3 transformed(0.0f, 0.0f, 0.0f);

			forward.transformByRows(reinterpret_cast<Matrix3 *>(&animation->_startMatrix), &transformed);
			entry->forward = transformed;
			memcpy(entry->startMatrix._m, animation->_startMatrix._m, sizeof(entry->startMatrix._m));
			animation = static_cast<E3d::Animation *>(animation->_nextLink);
			++entry;
			++index;
		}

		_animTable = entries;

		return entries;
	}

	if (count <= 0) {
		_animTable = entries;

		return entries;
	}

	for (int32 i = 0; i < count; i++) {
		E3d::Animation *found = _dllObject->_animationHead;
		int32 foundIndex = 0;

		while (found && scumm_stricmp(names[i], found->_name) != 0) {
			found = static_cast<E3d::Animation *>(found->_nextLink);
			++foundIndex;
		}

		if (!found) {
			foundIndex = -1;
		}

		entry->index = foundIndex;

		if (foundIndex < 0) {
			_engine->_debugLog->logError("Cant Find %s animation in body %s", names[i], _dllObject->_name);

			return nullptr;
		}

		E3d::Animation *animation = nullptr;
		int32 total = _dllObject->_animationCount;

		if (total) {
			int32 position = foundIndex % total;

			if (_dllObject->_animationTable) {
				animation = _dllObject->_animationTable[position];
			} else {
				animation = _dllObject->_animationHead;

				int32 step = 0;

				while (animation && position != step) {
					animation = static_cast<E3d::Animation *>(animation->_nextLink);
					++step;
				}
			}
		}

		entry->animation = animation;

		if (!animation) {
			warning("Entity::buildAnimTable(): animation '%s' of body '%s' is missing", names[i], _dllObject->_name);
			entry = reinterpret_cast<AnimTableEntry *>(reinterpret_cast<uint8 *>(entry) + sizeof(AnimTableEntry));

			continue;
		}

		entry->frameCount = animation->_frameCount;
		entry->distance = animation->_distance;
		entry->direction._x = animation->_direction._x;
		entry->direction._y = animation->_direction._y;
		entry->direction._z = animation->_direction._z;
		entry->startPosition._x = animation->_startPosition._x;
		entry->startPosition._y = animation->_startPosition._y;
		entry->startPosition._z = animation->_startPosition._z;

		Vec3 forward(0.0f, 0.0f, -1.0f);
		Vec3 transformed(0.0f, 0.0f, 0.0f);

		forward.transformByRows(reinterpret_cast<Matrix3 *>(&animation->_startMatrix), &transformed);
		entry->forward = transformed;
		memcpy(entry->startMatrix._m, animation->_startMatrix._m, sizeof(entry->startMatrix._m));
		++entry;
	}

	_animTable = entries;

	return entries;
}

void Entity::setFlag(int flag, int enable) {
	if ((flag & 0xFFFF0000) != 0) {
		uint32 selector = (uint32)flag & 0xFF0000;

		if (selector != 0) {
			E3d::ObjectNode *node = _dllObject->_parts.head;

			while (node) {
				E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

				if (part->_kindTag == E3d::kTagMesh) {
					E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->_object);

					switch (selector) {
					case 0x10000:
						if (enable) {
							mesh->_flags |= 0x2000;
						} else {
							mesh->_flags &= ~0x2000u;
						}

						break;

					case 0x30000:
						if ((mesh->_flags & kMeshFlagSkinBone) != 0) {
							mesh = static_cast<E3d::SkinBone *>(mesh->_attachment)->_flesh;
						}

						if (enable) {
							mesh->_flags &= ~2u;
						} else {
							mesh->_flags |= 2;
						}

						break;

					case 0x40000:
						if ((mesh->_flags & kMeshFlagSkinBone) != 0) {
							mesh = static_cast<E3d::SkinBone *>(mesh->_attachment)->_flesh;
						}

						if (enable) {
							mesh->_flags &= ~4u;
						} else {
							mesh->_flags |= 4;
						}

						break;

					default:
						break;
					}
				}

				if (part->_kindTag == E3d::kTagCamera) {
					E3d::Camera *camera = static_cast<E3d::Camera *>(part->_object);

					if (selector == 327680) {
						if (enable) {
							camera->_flags |= 0x400;
						} else {
							camera->_flags &= ~0x400u;
						}
					} else if (selector == 393216) {
						if (enable) {
							camera->_flags |= 0x200;
						} else {
							camera->_flags &= ~0x200u;
						}
					}
				}

				if (part->_kindTag == E3d::kTagLight) {
					E3d::Light *light = static_cast<E3d::Light *>(part->_object);

					if (selector == 0x20000) {
						if (enable) {
							light->_flags &= ~2u;
						} else {
							light->_flags |= 2;
						}
					}
				}

				node = part->_nextLink;
			}
		}

		uint32 group = (uint32)flag & 0xFF000000;

		if (group == 0x1000000) {
			if (enable) {
				_dllObject->_flags &= 0xFFFFFFEF;
			} else {
				_dllObject->_flags |= 0x10;
			}
		} else if (group == 0x2000000) {
			E3d::BodyPart *part = static_cast<E3d::BodyPart *>(_dllObject->_parts.head);

			if (!part) {
				warning("Entity::setFlag(): body '%s' has no part", _dllObject->_name);

				return;
			}

			if (enable) {
				part->_flags |= 4;
			} else {
				part->_flags &= 0xFFFFFFFB;
			}

			part->_offset._x = 0.0f;
			part->_offset._y = 0.0f;
			part->_offset._z = 0.0f;
		}
	} else {
		if ((flag & 0x20) != 0) {
			_dllObject->_shown = enable;
		}

		if (enable) {
			_flags = (uint32)flag | _flags;
		} else {
			_flags = ~(uint32)flag & _flags;
		}
	}
}

char *Entity::nameOf(Entity *entity) {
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

		E3d::ObjectNode *node = _dllObject->_parts.head;

		while (node) {
			E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

			if (part->_kindTag == E3d::kTagCamera) {
				E3d::Camera *camera = static_cast<E3d::Camera *>(part->_object);

				if (selector == 327680) {
					if ((camera->_flags & 0x400) != 0) {
						return 1;
					}
				} else if (selector == 393216 && (camera->_flags & 0x200) != 0) {
					return 1;
				}
			}

			if (part->_kindTag == E3d::kTagLight && selector == 0x20000 && (static_cast<E3d::Light *>(part->_object)->_flags & 2) == 0) {
				return 1;
			}

			node = part->_nextLink;
		}

		return 0;
	}

	return (flag & _flags) != 0;
}

int Entity::queryState(char which) {
	Scene *scene = _engine->_lucifer->_currentScene;
	E3d::E3dApi *api = _engine->_lucifer->_api;

	if ((which & 1) != 0) {
		E3d::ObjectNode *node = _dllObject->_parts.head;
		int mask = 1024;

		if (node) {
			while (node) {
				E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

				if (part->_kindTag == E3d::kTagMesh) {
					E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->_object);

					mesh->_currentPass = 0;
					mesh->_currentProjectedVertices = mesh->_projectedVertices[0];

					if (_engine->_lucifer->_currentSceneCameraBody) {
						api->updateMeshForCamera(mesh, _engine->_lucifer->_currentSceneCameraBody, scene->_e3dScene);
					}

					mask = (uint16)mesh->_passFlags[0] & 0x400 & (uint16)mask;
				}

				node = part->_nextLink;
			}

			if (!mask) {
				return 1;
			}
		}
	} else if ((which & 2) != 0) {
		E3d::ObjectNode *node = _dllObject->_parts.head;

		if (!node) {
			return 1;
		}

		while (true) {
			E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

			if (part->_kindTag == E3d::kTagMesh) {
				E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->_object);
				uint32 meshFlags = mesh->_flags;

				if ((meshFlags & 1) == 0 || ((meshFlags & kMeshFlagSkinBone) != 0 && (static_cast<E3d::SkinBone *>(mesh->_attachment)->_flesh->_flags & 1) == 0)) {
					break;
				}
			}

			if (part->_kindTag == E3d::kTagLight && (static_cast<E3d::Light *>(part->_object)->_flags & 2) == 0) {
				break;
			}

			node = part->_nextLink;

			if (!node) {
				return 1;
			}
		}
	} else if ((which & 4) != 0) {
		E3d::ObjectNode *node = _dllObject->_parts.head;

		if (!node) {
			return 1;
		}

		while (true) {
			E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

			if (part->_kindTag == E3d::kTagMesh) {
				E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->_object);
				uint32 meshFlags = mesh->_flags;

				if ((meshFlags & 0x10000000) == 0 || ((meshFlags & kMeshFlagSkinBone) != 0 && (static_cast<E3d::SkinBone *>(mesh->_attachment)->_flesh->_flags & 0x10000000) == 0)) {
					break;
				}
			}

			if (part->_kindTag == E3d::kTagLight && (static_cast<E3d::Light *>(part->_object)->_flags & 0x1000) == 0) {
				break;
			}

			node = part->_nextLink;

			if (!node) {
				return 1;
			}
		}
	} else {
		if ((which & 8) != 0) {
			return (_dllObject->_flags >> 3) & 1;
		}

		if ((which & 0x10) != 0) {
			return (_dllObject->_flags >> 4) & 1;
		}
	}

	return 0;
}

int Entity::setVisibility(char which, int visible) {
	E3d::E3dApi *api = _engine->_lucifer->_api;

	if ((which & 2) != 0) {
		E3d::ObjectNode *node = _dllObject->_parts.head;

		while (node) {
			E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

			if (part->_kindTag == E3d::kTagMesh) {
				E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->_object);

				if (visible) {
					api->setMeshFlags(mesh, 1);

					if ((mesh->_flags & kMeshFlagSkinBone) != 0) {
						api->setMeshFlags(static_cast<E3d::SkinBone *>(mesh->_attachment)->_flesh, 1);
					}
				} else {
					api->clearMeshFlags(mesh, 1);

					if ((mesh->_flags & kMeshFlagSkinBone) != 0) {
						api->clearMeshFlags(static_cast<E3d::SkinBone *>(mesh->_attachment)->_flesh, 1);
					}
				}
			}

			if (part->_kindTag == E3d::kTagLight) {
				E3d::Light *light = static_cast<E3d::Light *>(part->_object);

				if (visible) {
					light->_flags = light->_flags | 2;
				} else {
					light->_flags = light->_flags & 0xFFFFFFFD;
				}
			}

			node = part->_nextLink;
		}
	}

	if ((which & 4) != 0) {
		E3d::ObjectNode *node = _dllObject->_parts.head;

		while (node) {
			E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

			if (part->_kindTag == E3d::kTagMesh) {
				E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->_object);

				if (visible) {
					api->setMeshFlags(mesh, 0x10000000);

					if ((mesh->_flags & kMeshFlagSkinBone) != 0) {
						api->setMeshFlags(static_cast<E3d::SkinBone *>(mesh->_attachment)->_flesh, 0x10000000);
					}
				} else {
					api->clearMeshFlags(mesh, 0x10000000);

					if ((mesh->_flags & kMeshFlagSkinBone) != 0) {
						api->clearMeshFlags(static_cast<E3d::SkinBone *>(mesh->_attachment)->_flesh, 0x10000000);
					}
				}
			}

			if (part->_kindTag == E3d::kTagLight) {
				E3d::Light *light = static_cast<E3d::Light *>(part->_object);

				if (visible) {
					light->_flags = light->_flags | 0x1000;
				} else {
					light->_flags = light->_flags & 0xFFFFEFFF;
				}
			}

			node = part->_nextLink;
		}
	}

	if ((which & 8) != 0) {
		if (visible) {
			_dllObject->_flags = _dllObject->_flags | 8;
		} else {
			_dllObject->_flags = _dllObject->_flags & 0xFFFFFFF7;
		}
	}

	if ((which & 0x10) != 0) {
		if (visible) {
			_dllObject->_flags = _dllObject->_flags | 0x10;

			return 1;
		}

		_dllObject->_flags = _dllObject->_flags & 0xFFFFFFEF;
	}

	return 1;
}

int Entity::isLinkedTo(Entity *other) {
	if (!other) {
		return 0;
	}

	E3d::ObjectNode *node = other->_dllObject->_parts.head;
	E3d::ObjectNode *own = _firstChild->_object;

	while (node) {
		E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

		if (part->_kindTag == E3d::kTagMesh) {
			E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->_object);

			if ((mesh->_flags & kMeshFlagSkinBone) != 0 && static_cast<E3d::SkinBone *>(mesh->_attachment)->_flesh == own) {
				return 1;
			}
		}

		node = part->_nextLink;
	}

	return 0;
}

LookAt *Entity::createLookAt(int mask, const char *childName, const char *options) {
	E3d::ObjectNode *node = _dllObject->_parts.head;

	while (node && scumm_stricmp(childName, node->_name) != 0) {
		node = node->_nextLink;
	}

	if (!node) {
		_engine->_debugLog->logError("non trovo l'object %s nell'ntt %s", childName, getName());

		return nullptr;
	}

	E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);
	LookAt *data = static_cast<LookAt *>(part->_lookAtData);

	if (!data) {
		data = new LookAt();
		data->_posed = 0;
		data->_settled = 0;
		data->_flags = 0;
		data->_fovX = 140.0f;
		data->_fovY = 170.0f;
		data->_blend = -1.0f;
		data->_blendSpeed = 0.1f;
		data->_eye._x = 0.0f;
		data->_eye._y = 0.0f;
		data->_eye._z = 0.0f;
		part->_lookAtData = data;
	}

	data->_flags |= (uint32)mask;
	_lookAtFlagMask |= (uint32)mask;

	if (options) {
		TextStream stream(_engine->_textContext);
		char token[TextStream::kTokenBufferSize];

		stream.openMemory(options, -1);

		while (stream.getToken(0, token) >= 0) {
			if (scumm_stricmp(token, "fovx") == 0) {
				stream.readFloat(&data->_fovX, 0);
			} else if (scumm_stricmp(token, "fovy") == 0) {
				stream.readFloat(&data->_fovY, 0);
			} else if (scumm_stricmp(token, "fov") == 0) {
				stream.readFloat(&data->_fovX, 0);
				stream.readFloat(&data->_fovY, 0);
			} else if (scumm_stricmp(token, "eye") != 0) {
				if (scumm_stricmp(token, "blendspeed") == 0) {
					stream.readFloat(&data->_blendSpeed, 0);
				}
			} else if (stream.readFloat(&data->_eye._x, 0)) {
				if (stream.readFloat(&data->_eye._y, 0)) {
					stream.readFloat(&data->_eye._z, 0);
				}
			}
		}
	}

	part->_flags |= 0x10;
	part->_poseCallback = LookAt::updateCallback;
	part->_lookAtData = data;
	data->_entity = this;
	_lookAt = data;

	return data;
}

void Entity::dispatchFrameCallbacks(E3d::Body *body, int time, int frames) {
	Entity *entity = reinterpret_cast<Entity *>(body->_userData);

	if (!time) {
		if (entity->_frameCallbackStart) {
			entity->_frameCallbackStart(entity, entity->_frameCallbackData, 0, frames);
		}
	}

	if (entity->_frameCallbackStep && time > 0) {
		if (time < frames) {
			entity->_frameCallbackStep(entity, entity->_frameCallbackData, time, frames);
		}
	}

	if (time == frames) {
		if (entity->_frameCallbackEnd) {
			entity->_frameCallbackEnd(entity, entity->_frameCallbackData, time, frames);
		}
	}
}

void Entity::setFrameCallbacks(int which, EntityFrameCallback callback, void *userData) {
	_frameCallbackData = userData;
	_dllObject->_userData = reinterpret_cast<char **>(this);

	if (which) {
		if (which == 1) {
			_frameCallbackEnd = callback;
		} else if (which == 2) {
			_frameCallbackStep = callback;
		}
	} else {
		_frameCallbackStart = callback;
	}

	_dllObject->_startCallback = dispatchFrameCallbacks;
	_dllObject->_tickCallback = dispatchFrameCallbacks;
	_dllObject->_endCallback = dispatchFrameCallbacks;
}

void Entity::childHookCallback(E3d::BodyPart *part, int time, int frames) {
	E3d::BodyPart *parent = part->_parent;
	ChildHookCallback hook = reinterpret_cast<ChildHookCallback>(part->_hookFunction);

	if (parent) {
		hook(part->_hookData, parent->_matrixPointer, parent->_positionPointer, part->_matrixPointer, part->_positionPointer, time, frames);
	} else {
		hook(part->_hookData, nullptr, nullptr, part->_matrixPointer, part->_positionPointer, time, frames);
	}
}

void Entity::setChildHook(const char *childName, ChildHookCallback hook, void *userData) {
	E3d::ObjectNode *node = _dllObject->_parts.head;

	if (!node) {
		return;
	}

	while (scumm_stricmp(childName, node->_name) != 0) {
		node = node->_nextLink;

		if (!node) {
			return;
		}
	}

	E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

	if (hook) {
		part->_hookFunction = reinterpret_cast<void *>(hook);
		part->_hookData = userData;
		part->_flags |= 0x10;
		part->_poseCallback = childHookCallback;
	} else {
		part->_flags &= 0xFFFFFFEF;
		part->_hookFunction = nullptr;
		part->_hookData = nullptr;
		part->_poseCallback = nullptr;
	}
}

void Entity::clearChildHooks() {
	E3d::ObjectNode *node = _dllObject->_parts.head;

	while (node) {
		E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

		part->_flags &= 0xFFFFFFEF;
		part->_hookFunction = nullptr;
		part->_hookData = nullptr;
		part->_poseCallback = nullptr;
		node = part->_nextLink;
	}
}

int Entity::linkBody(Entity *child, const char *partName) {
	if (!child) {
		return 0;
	}

	E3d::ObjectNode *node = _dllObject->_parts.head;

	if (!node) {
		return 0;
	}

	while (scumm_stricmp(partName, node->_name) != 0) {
		node = node->_nextLink;

		if (!node) {
			return 0;
		}
	}

	child->_firstChild->_parent = static_cast<E3d::BodyPart *>(node);
	child->_dllObject->_flags |= 0x40;

	return 1;
}

int Entity::attachChild(Entity *child, const char *childPartName, const char *partName) {
	if (!child) {
		return 0;
	}

	E3d::ObjectNode *node = _dllObject->_parts.head;

	if (!node) {
		return 0;
	}

	while (scumm_stricmp(partName, node->_name) != 0) {
		node = node->_nextLink;

		if (!node) {
			return 0;
		}
	}

	E3d::ObjectNode *childNode = child->_dllObject->_parts.head;

	if (!childNode) {
		return 0;
	}

	while (scumm_stricmp(childPartName, childNode->_name) != 0) {
		childNode = childNode->_nextLink;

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

	E3d::ObjectNode *node = _dllObject->_parts.head;

	if (!node) {
		return 0;
	}

	while (scumm_stricmp(partName, node->_name) != 0) {
		node = node->_nextLink;

		if (!node) {
			return 0;
		}
	}

	E3d::ObjectNode *childNode = child->_dllObject->_parts.head;

	if (!childNode) {
		return 0;
	}

	while (scumm_stricmp(childPartName, childNode->_name) != 0) {
		childNode = childNode->_nextLink;

		if (!childNode) {
			return 0;
		}
	}

	static_cast<E3d::BodyPart *>(childNode)->_parent = static_cast<E3d::BodyPart *>(node);

	return 1;
}

int Entity::unlinkBody() {
	_firstChild->_parent = nullptr;
	_dllObject->_flags &= ~0x40u;

	return 1;
}

E3d::Mesh *Entity::getChildPayload(const char *childName) {
	E3d::ObjectNode *node = _dllObject->_parts.head;

	if (!node) {
		return nullptr;
	}

	while (scumm_stricmp(childName, node->_name) != 0) {
		node = node->_nextLink;

		if (!node) {
			return nullptr;
		}
	}

	return static_cast<E3d::Mesh *>(static_cast<E3d::BodyPart *>(node)->_object);
}

EntityFilm *Entity::findFilm(const char *name) {
	E3d::NodeListEntry *entry = static_cast<E3d::NodeListEntry *>(_dllObject->_sensorSets.findByName(name, E3d::kTagSensorSet));

	if (entry) {
		return static_cast<EntityFilm *>(static_cast<E3d::SensorSet *>(entry->item)->_userPointer);
	}

	return nullptr;
}

EntityFilm *Entity::attachFilm(const char *name, EntityFilmCallback callback, void *userData) {
	E3d::NodeListEntry *entry = static_cast<E3d::NodeListEntry *>(_dllObject->_sensorSets.findByName(name, E3d::kTagSensorSet));

	if (!entry) {
		return nullptr;
	}

	E3d::SensorSet *sensor = static_cast<E3d::SensorSet *>(entry->item);
	EntityFilm *attached = new EntityFilm();

	attached->_sensor = sensor;
	attached->_entity = this;
	attached->_callback = callback;
	attached->_userData = userData;
	sensor->_callback = EntityFilm::filmCallback;
	sensor->_userPointer = attached;
	_film = attached;

	return attached;
}

int Entity::advanceAnimation(int ticks) {
	return _engine->_lucifer->_api->advanceAnimation(_dllObject, ticks);
}

EntitySet::EntitySet(const char *setName, ZeroComicoEngine *engine) {
	_patternStream = new TextStream(engine->_textContext);
	_count = 0;
	_head = nullptr;
	_tail = nullptr;
	Common::strlcpy(_name, setName, sizeof(_name));
	_liveCount = 0;
	memset(_filterText, 0, sizeof(_filterText));
	_fillMode = 0;
	_iterateMode = 0;
	_patternText = nullptr;
	_token[0] = 0;
	_cursor = nullptr;
}

EntitySet::EntitySet(ZeroComicoEngine *engine) {
	_patternStream = new TextStream(engine->_textContext);
	_count = 0;
	_head = nullptr;
	_tail = nullptr;
	Common::strlcpy(_name, "entities", sizeof(_name));
	_liveCount = 0;
	memset(_filterText, 0, sizeof(_filterText));
	_fillMode = 0;
	_iterateMode = 0;
	_patternText = nullptr;
	_token[0] = 0;
	_cursor = nullptr;
}

EntitySet::~EntitySet() {
	clear();
	delete _patternStream;
	_patternStream = nullptr;
}

int EntitySet::add(Entity *entity) {
	if (!find(entity->getName())) {
		int result = appendNode(entity);

		if (!result) {
			return result;
		}

		++_liveCount;
	}

	return 1;
}

int EntitySet::addNoCheck(Entity *entity) {
	int result = appendNode(entity);

	if (result) {
		++_liveCount;

		return 1;
	}

	return result;
}

int EntitySet::removeEntity(Entity *entity) {
	EntitySetNode *node = _head;

	if (node) {
		while (entity != node->_entity) {
			node = node->_next;

			if (!node) {
				return 1;
			}
		}

		EntitySetNode *following = node->_next;

		if (following) {
			EntitySetNode *previous = node->_prev;

			if (previous) {
				previous->_next = following;
				node->_next->_prev = node->_prev;
			} else {
				_head = following;
				node->_next->_prev = nullptr;
			}
		} else {
			EntitySetNode *previous = node->_prev;

			if (!previous) {
				_tail = nullptr;
				_head = nullptr;
				_count = 0;
				_liveCount = _liveCount - 1;

				return 1;
			}

			previous->_next = nullptr;
			_tail = node->_prev;
		}

		--_count;
		--_liveCount;
	}

	return 1;
}

int EntitySet::removeByName(const char *entityName) {
	EntitySetNode *node = _head;

	if (node) {
		while (scumm_stricmp(entityName, node->_entity->getName()) != 0) {
			node = node->_next;

			if (!node) {
				return 1;
			}
		}

		EntitySetNode *following = node->_next;

		if (following) {
			EntitySetNode *previous = node->_prev;

			if (previous) {
				previous->_next = following;
				node->_next->_prev = node->_prev;
			} else {
				_head = following;
				node->_next->_prev = nullptr;
			}
		} else {
			EntitySetNode *previous = node->_prev;

			if (!previous) {
				_tail = nullptr;
				_head = nullptr;
				_count = 0;
				_liveCount = _liveCount - 1;

				return 1;
			}

			previous->_next = nullptr;
			_tail = node->_prev;
		}

		--_count;
		--_liveCount;
	}

	return 1;
}

int EntitySet::clear() {
	EntitySetNode *node = _head;

	while (node) {
		EntitySetNode *following = node->_next;

		delete node;
		node = following;
	}

	_head = nullptr;
	_tail = nullptr;
	_count = 0;
	_liveCount = 0;

	return 1;
}

Entity *EntitySet::find(const char *entityName) {
	EntitySetNode *node = _head;

	if (!node) {
		return nullptr;
	}

	while (true) {
		Entity *entity = node->_entity;

		if (scumm_stricmp(entityName, entity->getName()) == 0) {
			return entity;
		}

		node = node->_next;

		if (!node) {
			return nullptr;
		}
	}
}

int EntitySet::beginIterate(int mode, const char *pattern) {
	_iterateMode = mode;

	if (!pattern) {
		_iterateMode = 0;
	}

	if (_iterateMode == 1) {
		_patternStream->openMemory(pattern, -1);
		_patternStream->setFlags(_patternStream->getFlags() & ~(uint32)kTextMacros);
		_patternText = pattern;
		_cursor = nullptr;
	} else {
		_cursor = _head;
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
		int modeValue = _iterateMode;

		if (!modeValue) {
			break;
		}

		if (modeValue != 1) {
			return nullptr;
		}

		bool scanList = false;

		if (!_cursor) {
			if (_patternStream->getToken(0, _token) < 0) {
				return nullptr;
			}

			Entity *found = find(_token);

			if (found) {
				return found;
			}

			if (hasChar(_token, 42)) {
				_cursor = _head;
				scanList = true;
			}
		} else {
			scanList = true;
		}

		if (scanList) {
			EntitySetNode *node = _cursor;
			Entity *entity = node->_entity;

			_cursor = node->_next;

			if (!TokenReader::matchWildcardLowerAlt(_token, entity->getName())) {
				return entity;
			}
		}
	}

	EntitySetNode *node = _cursor;

	if (!node) {
		return nullptr;
	}

	Entity *entity = node->_entity;

	_cursor = node->_next;

	return entity;
}

int EntitySet::appendNode(Entity *entity) {
	EntitySetNode *node = new EntitySetNode();

	node->_entity = nullptr;
	node->_next = nullptr;
	node->_prev = nullptr;

	if (entity) {
		node->_entity = entity;
	}

	if (_head) {
		_tail->_next = node;
		node->_prev = _tail;
		node->_next = nullptr;
		_tail = node;
		++_count;
	} else {
		_head = node;
		_tail = node;
		node->_next = nullptr;
		node->_prev = nullptr;
		_count = 1;
	}

	return 1;
}

BodyHandle::BodyHandle(E3d::Scene *scene, E3d::Mesh *mesh, Entity *owner, ZeroComicoEngine *engine) {
	_engine = engine;
	_entity = owner;
	_e3dScene = scene;
	_body = mesh;
	mesh->_flags |= 6;
	_name = mesh->_name;
	_vertexCount = mesh->_vertexCount;
	_faceCount = mesh->_faceCount;
	_groupCount = mesh->_groupCount;
	_initialVertexCount = _vertexCount;
	_initialFaceCount = _faceCount;
	_initialGroupCount = _groupCount;
	_rotation = &mesh->_rotation;
	_position = &mesh->_position;
	_vertices = mesh->_vertices;
	_lightAccumulators = mesh->_lightAccumulators;
	_faceVertexIndices = mesh->_faceVertexIndices;
	_faceUvs = mesh->_faceUvs;
}

Entity *BodyHandle::getEntity() {
	return _entity;
}

E3d::MeshGroup *BodyHandle::getSubMesh(int index, uint32 *firstFace, int *faceCountOut) {
	E3d::MeshGroup *group = &static_cast<E3d::MeshGroup *>(_body->_groups)[index];

	if (firstFace) {
		*firstFace = (uint32)group->firstIndexOffset / 6u;
	}

	if (faceCountOut) {
		*faceCountOut = group->faceCount;
	}

	return group;
}

uint32 BodyHandle::setSubMesh(int index, const char *materialName, int firstFace, int faceCountIn) {
	E3d::MeshGroup *group = &static_cast<E3d::MeshGroup *>(_body->_groups)[index];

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
	_body->_flags &= ~0x80u;

	return _engine->_lucifer->_api->prepareMesh(_e3dScene, _body);
}

E3d::FlcPlayer *FlcPlayer::create(E3d::E3dApi *api, int flags, const char *fileName, E3d::PixelFormat *format, int width, int height, int pitch, int delay) {
	return E3d::FlcPlayer::create(api, flags, fileName, format, width, height, pitch, delay);
}

E3d::FlcPlayer *FlcPlayer::rewind(E3d::FlcPlayer *player) {
	return E3d::FlcPlayer::rewind(player);
}

void FlcPlayer::destroy(E3d::FlcPlayer *player) {
	E3d::FlcPlayer::destroy(player);
}

void FlcPlayer::freePalette(E3d::FlcPlayer *player) {
	if ((player->_format._flags & 1) != 0) {
		if (player->_format._palette) {
			free(player->_format._palette);
			player->_format._palette = nullptr;
		}
	}
}

int FlcPlayer::nextFrame(E3d::FlcPlayer *player, uint8 *buffer) {
	return E3d::FlcPlayer::decodeFrame(player, buffer);
}

Layer::Layer(void *layerObject, int layerKind, ZeroComicoEngine *engine) {
	_engine = engine;
	_kind = layerKind;
	_object = layerObject;
	_pitch = 0;
	_height = 0;
	_width = 0;
	_bytesPerPixel = 0;
	_player = nullptr;
	_font = nullptr;
	_frameDelay = 0;
	_frameCountdown = 0;

	if (layerKind == 1) {
		E3d::Texture *texture = static_cast<E3d::Material *>(layerObject)->_texture;

		if (texture) {
			_width = texture->_width;
			_height = texture->_height;
			_pitch = texture->_pitch;
			_bytesPerPixel = texture->_pixelFormat._bytesPerPixel;
		}
	} else if (layerKind == 3) {
		E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(layerObject);

		_width = pixmap->_width;
		_height = pixmap->_height;
		_pitch = pixmap->_pitch;
		_bytesPerPixel = pixmap->_format->_format._bytesPerPixel;
	}
}

void Layer::refreshSize() {
	if (_kind == 3) {
		E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(_object);

		_width = pixmap->_width;
		_height = pixmap->_height;
		_pitch = pixmap->_pitch;
	}
}

void *Layer::lock() {
	if (_kind != 1) {
		if (_kind == 3) {
			static_cast<E3d::Pixmap *>(_object)->getBuffer(0, -1);
		}

		return nullptr;
	}

	E3d::Texture *texture = static_cast<E3d::Material *>(_object)->_texture;

	if (!texture) {
		return nullptr;
	}

	return texture->lock(0);
}

int Layer::unlock() {
	if (_kind == 1) {
		E3d::Texture *texture = static_cast<E3d::Material *>(_object)->_texture;

		if (texture) {
			texture->unlock(0);
		}

		return 0;
	}

	if (_kind == 3) {
		return static_cast<E3d::Pixmap *>(_object)->unlock(0, -1) ? 1 : 0;
	}

	return _kind - 3;
}

int Layer::setColor(int color, int overlay) {
	E3d::E3dApi *api = _engine->_lucifer->_api;
	float red = (float)((double)((color >> 16) & 0xFF) * 0.00392156862745098);
	float green = (float)((double)((color >> 8) & 0xFF) * 0.00392156862745098);
	float blue = (float)((double)(color & 0xFF) * 0.00392156862745098);

	if (_kind == 1) {
		E3d::Material *material = static_cast<E3d::Material *>(_object);

		material->_diffuse._r = red;
		material->_diffuse._g = green;
		material->_diffuse._b = blue;

		return api->refreshMaterial(material);
	}

	if (_kind == 3) {
		E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(_object);

		if (overlay) {
			E3d::FontContext *context = pixmap->_fontContext;

			if (context) {
				context->_color._r = red;
				context->_color._g = green;
				context->_color._b = blue;
				context->_color._a = 1.0f;
			}
		} else {
			pixmap->_masterColor._r = red;
			pixmap->_masterColor._g = green;
			pixmap->_masterColor._b = blue;
			pixmap->_masterColor._a = (float)((double)((color >> 24) & 0xFF) * 0.00392156862745098);
		}
	}

	return color;
}

int Layer::setTexture(E3d::FlcPlayer *newPlayer, int delay) {
	int value = delay;

	_player = newPlayer;

	if (delay <= 0) {
		value = 1;
	}

	_frameDelay = value;
	_frameCountdown = value;
	FlcPlayer::rewind(newPlayer);

	return 0;
}

int Layer::refresh() {
	if (_player) {
		FlcPlayer::rewind(_player);
	}

	return 0;
}

E3d::FlcPlayer *Layer::loadTexture(const char *fileName, int loop, int delay) {
	E3d::E3dApi *api = _engine->_lucifer->_api;
	Common::String savedDirectory(api->_paths.getCurrentDirectory());
	E3d::Texture *texture = nullptr;

	if (_kind == 1) {
		texture = static_cast<E3d::Material *>(_object)->_texture;
	}

	if (texture) {
		api->_paths.changeDirectory(texture->_path);
	} else {
		warning("Layer::loadTexture(): layer has no texture");
	}

	_player = FlcPlayer::create(api, (loop != 0 ? 4 : 0) | 1, fileName, texture ? &texture->_pixelFormat : nullptr, _width, _height, _pitch, 0);

	int value = delay;

	if (delay <= 0) {
		value = 1;
	}

	_frameDelay = value;
	_frameCountdown = value;
	_engine->_lucifer->changeDirectory(savedDirectory.c_str());

	return _player;
}

int Layer::tick() {
	if (_player) {
		int countdown = _frameCountdown;

		if (countdown <= 0) {
			uint8 *buffer = static_cast<uint8 *>(lock());

			FlcPlayer::nextFrame(_player, buffer);
			unlock();
		} else {
			int remaining = countdown - 1;

			_frameCountdown = remaining;

			if (remaining <= 0) {
				_frameCountdown = _frameDelay;

				uint8 *buffer = static_cast<uint8 *>(lock());

				FlcPlayer::nextFrame(_player, buffer);
				unlock();
			}
		}
	}

	return 1;
}

int Layer::savePixmap(const char *fileName) {
	if (_kind == 3) {
		return _engine->_lucifer->_api->savePixmap(static_cast<E3d::Pixmap *>(_object), fileName) ? 1 : 0;
	}

	return 0;
}

int Layer::loadPixmap(const char *fileName) {
	if (_kind == 3) {
		return _engine->_lucifer->_api->loadPixmap(static_cast<E3d::Pixmap *>(_object), fileName) ? 1 : 0;
	}

	return 0;
}

void Layer::copyFrom(Layer *source) {
	if (_kind == 3 && source->_kind == 3) {
		float rect[4] = { 0.0f, 0.0f, 1.0f, 1.0f };

		_engine->_lucifer->_api->stretchPixmap(static_cast<E3d::Pixmap *>(source->_object), static_cast<E3d::Pixmap *>(_object), rect);

		return;
	}

	if (_width == source->_width && _height == source->_height && _bytesPerPixel == source->_bytesPerPixel) {
		uint8 *destinationRow = static_cast<uint8 *>(lock());

		if (destinationRow) {
			uint8 *sourceRow = static_cast<uint8 *>(source->lock());

			if (sourceRow) {
				for (int y = 0; y < _height; y++) {
					memcpy(destinationRow, sourceRow, _width * _bytesPerPixel);
					sourceRow += source->_pitch;
					destinationRow += _pitch;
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
	if (_kind == 1) {
		if (which == 1) {
			E3d::Texture *texture = static_cast<E3d::Material *>(_object)->_texture;

			if (texture->_subTextures) {
				return _engine->_lucifer->_api->setTextureFrame(texture, value);
			}
		}

		return which - 1;
	}

	if (_kind == 3) {
		if (!which) {
			E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(_object);

			pixmap->_flags = pixmap->_flags & 0xFFFFFFBF | ((value == 0) << 6);

			return (int)pixmap->_flags;
		}

		return which;
	}

	return _kind - 3;
}

bool Layer::setFont(const char *fontName, float scaleX, float scaleY) {
	E3d::E3dApi *api = _engine->_lucifer->_api;

	_font = api->findFont(fontName);

	if (!_font) {
		return false;
	}

	E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(_object);

	if (!pixmap->_fontContext) {
		api->initTextContext(pixmap, _font);
	}

	if (scaleX > 0.0f) {
		pixmap->_fontContext->_scaleX = scaleX;
	}

	if (scaleY > 0.0f) {
		pixmap->_fontContext->_scaleY = scaleY;
	}

	return true;
}

int Layer::fillRect(float x0, float y0, float x1, float y1) {
	if (_kind == 3) {
		float rect[4];

		rect[0] = x0 * 0.0099999998f;
		rect[1] = y0 * 0.0099999998f;
		rect[2] = x1 * 0.0099999998f;
		rect[3] = y1 * 0.0099999998f;

		return _engine->_lucifer->_api->clearPixmapRect(static_cast<E3d::Pixmap *>(_object), rect);
	}

	return 0;
}

int Layer::draw() {
	if (_kind == 3) {
		return _engine->_lucifer->_api->drawPixmap(static_cast<E3d::Pixmap *>(_object), _engine->_lucifer->_currentScene->_e3dScene);
	}

	return 0;
}

double Layer::printfColored(Layer *layer, float x, float y, int color, const char *format, ...) {
	va_list arguments;
	char buffer[2048];

	va_start(arguments, format);
	vsnprintf(buffer, sizeof(buffer), format, arguments);
	va_end(arguments);

	if (layer->_kind == 3) {
		E3d::Font *textFont = layer->_font;
		E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(layer->_object);

		if (textFont) {
			if (!pixmap->_fontContext) {
				layer->_engine->_lucifer->_api->initTextContext(pixmap, textFont);
			}

			layer->setColor(color, 1);

			float scaledX = (float)((double)x * 0.01);
			float scaledY = (float)((double)y * 0.01);

			layer->_engine->_lucifer->_api->drawText(pixmap, buffer, textFont, scaledX, scaledY, 2.0f);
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

	if (layer->_kind == 3) {
		E3d::Font *textFont = layer->_font;
		E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(layer->_object);

		if (textFont) {
			if (!pixmap->_fontContext) {
				layer->_engine->_lucifer->_api->initTextContext(pixmap, textFont);
			}

			float scaledY = *y * 0.0099999998f;
			float scaledX = *x * 0.0099999998f;

			layer->_engine->_lucifer->_api->drawText(pixmap, buffer, textFont, scaledX, scaledY, 0.0f);
			*x = textFont->_textWidth * 100.0f;
			*y = textFont->_textHeight * 100.0f;
		}
	}
}

void Layer::setOrigin(float x, float y) {
	if (_kind == 3) {
		E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(_object);

		if ((pixmap->_flags & 0x80) != 0) {
			pixmap->layer.rectA._x = (float)((double)x * 0.01);
			pixmap->layer.rectA._y = (float)((double)y * 0.01);
		}
	}
}

void Layer::setRect(char style, float x0, float y0, float x1, float y1) {
	if (_kind == 3) {
		E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(_object);

		if ((pixmap->_flags & 0x80) != 0) {
			pixmap->layer.rectA._x = (float)((double)x0 * 0.01);
			pixmap->layer.rectA._y = (float)((double)y0 * 0.01);
			pixmap->layer.rectA._z = (float)((double)x1 * 0.01);
			pixmap->layer.rectA._w = (float)((double)y1 * 0.01);

			if (style) {
				pixmap->layer.mode = 5;
			} else {
				pixmap->layer.mode = 3;
			}
		}
	}
}

Scene::Scene(const char *sceneName, ZeroComicoEngine *engine) : _entities(engine), _engine(engine) {
	_e3dScene = _engine->_lucifer->_api->create(0, sceneName);
}

Scene::~Scene() {
	destroy();

	if (this == _engine->_lucifer->_currentScene) {
		_engine->_lucifer->_currentScene = nullptr;
	}
}

Entity *Scene::findEntity(const char *entityName) {
	return _entities.find(entityName);
}

void Scene::setCameraByName(const char *name, int mode) {
	Entity *entity = findEntity(name);

	setCamera(entity);
}

void Scene::destroy() {
	if (!_e3dScene) {
		return;
	}

	Lucifer *lucifer = _engine->_lucifer;
	int32 total = _entities._liveCount;
	Entity **list = new Entity *[total > 0 ? total : 1];
	int32 filled = 0;

	_entities.beginIterate(0, 0);

	for (Entity *entity = _entities.next(); entity; entity = _entities.next()) {
		if (filled < total) {
			list[filled] = entity;
		} else {
			warning("Scene::destroy(): entity set holds more entities than its live count");
		}

		++filled;
	}

	_entities.clear();

	for (int32 i = 0; i < total && i < filled; i++) {
		Entity *entity = list[i];

		if (entity) {
			entity->release();
			delete entity;
		}
	}

	delete[] list;
	_shownObjects.clear();
	_shownBodies.clear();

	LayerListNode *node = lucifer->_layerListHead;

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

	lucifer->_layerListHead = nullptr;
	lucifer->_layerListTail = nullptr;
	lucifer->_layerListCount = 0;
	lucifer->_api->destroyScene(_e3dScene);
	_e3dScene = nullptr;
}

int Scene::load() {
	E3d::E3dApi *api = _engine->_lucifer->_api;
	const char *startScript = _engine->_lucifer->_startScriptText;

	if (startScript) {
		runScript(startScript);
	}

	int result = api->prepareScene(_e3dScene) ? 1 : 0;

	if (result) {
		setViewport(0.0f, 0.0f, 100.0f, 100.0f);
		_engine->_debugLog->logError("\n*************************************************************");
		_engine->_debugLog->logError("Entities: %d\n", _e3dScene->_bodies.count);

		E3d::ObjectNode *node = _e3dScene->_bodies.head;

		while (node) {
			Entity *entity = new Entity(static_cast<E3d::Body *>(node), &_entities, _engine);

			_entities.add(entity);
			node = node->_nextLink;
		}

		_engine->_debugLog->logError("\n*************************************************************\n");
		_shownObjects.copyFrom(&_e3dScene->_bodiesAll);
		_shownBodies.copyFrom(&_e3dScene->_meshesSorted);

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

	return _engine->_lucifer->_api->setMeshMorph(mesh, partnerA, partnerB, value) != 0;
}

EntitySet *Scene::newEntitySet(int mode, const char *pattern, const char *name, int kind, int excludeFlags) {
	EntitySet *set = new EntitySet(name, _engine);

	if (!set) {
		return nullptr;
	}

	fillEntitySet(set, mode, pattern, kind, excludeFlags);

	if (set->_liveCount) {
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
		Common::strlcpy(dest->_filterText, pattern, sizeof(dest->_filterText));
	}

	dest->_fillMode = mode;
	_entities.beginIterate(mode, pattern);

	for (Entity *entity = _entities.next(); entity; entity = _entities.next()) {
		if ((!kind || entity->_kind == kind) && (!excludeFlags || (excludeFlags & (int)entity->_flags) == 0)) {
			dest->add(entity);
		}
	}

	return 1;
}

int Scene::resetTransient() {
	_shownObjects.reset();
	_shownBodies.reset();
	_entities.beginIterate(0, 0);

	for (Entity *entity = _entities.next(); entity; entity = _entities.next()) {
		entity->setFlag(32, 0);
	}

	E3d::ObjectNode *node = _e3dScene->_lights.head;

	while (node) {
		static_cast<E3d::Light *>(node)->_flags |= 2;
		node = node->_nextLink;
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

	if (alreadyShown && _shownObjects.find(entity->_dllObject)) {
		return 1;
	}

	int result = _shownObjects.addUnique(entity->_dllObject);

	if (!result) {
		return result;
	}

	entity->setFlag(32, 1);

	E3d::ObjectNode *node = entity->_dllObject->_parts.head;

	if (!node) {
		return 1;
	}

	while (node) {
		E3d::BodyPart *part = static_cast<E3d::BodyPart *>(node);

		if (part->_kindTag == E3d::kTagMesh) {
			E3d::Mesh *mesh = static_cast<E3d::Mesh *>(part->_object);

			if (!_shownBodies.find(mesh) && !_shownBodies.addUnique(mesh)) {
				return _engine->_debugLog->logError("\n\nERROR NELLA ADDSINGLE\n\n");
			}

			if ((mesh->_flags & kMeshFlagSkinBone) != 0) {
				mesh = static_cast<E3d::SkinBone *>(mesh->_attachment)->_flesh;
			}

			if (!_shownBodies.find(mesh) && !_shownBodies.addUnique(mesh)) {
				return _engine->_debugLog->logError("\n\nERROR NELLA ADDSINGLE\n\n");
			}
		}

		if (part->_kindTag == E3d::kTagLight) {
			static_cast<E3d::Light *>(part->_object)->_flags &= ~2u;
		}

		node = part->_nextLink;
	}

	return 1;
}

int Scene::showByName(const char *meshName) {
	E3d::ObjectNode *node = _e3dScene->_meshes.head;

	if (!node) {
		return 1;
	}

	while (scumm_stricmp(meshName, node->_name) != 0) {
		node = node->_nextLink;

		if (!node) {
			return 1;
		}
	}

	if (!_shownBodies.find(node) && !_shownBodies.addUnique(node)) {
		return _engine->_debugLog->logError("\n\nERROR NELLA ADDSINGLE\n\n");
	}

	return 1;
}

int Scene::hide(Entity *entity) {
	if (!entity) {
		return 0;
	}

	if (_shownObjects.find(entity->_dllObject)) {
		entity->setFlag(32, 0);

		ObjectList copy;

		copy.copyFrom(&_shownObjects);
		resetTransient();

		for (E3d::NodeListEntry *entry = copy._head; entry; entry = entry->next) {
			if (entry->item != entity->_dllObject) {
				Entity *shown = _entities.find(static_cast<E3d::ObjectNode *>(entry->item)->_name);

				show(shown, 1);
			}
		}
	}

	return 1;
}

int Scene::loadData(const char *path, char skipMask) {
	E3d::E3dApi *api = _engine->_lucifer->_api;
	const char *extension = api->_paths.getExtension(path);
	char buffer[256];

	if (extension == path) {
		Common::strlcpy(buffer, path, sizeof(buffer));
		Common::strlcat(buffer, ".p3d", sizeof(buffer));

		int result = api->loadBinary(_e3dScene, buffer) ? 1 : 0;

		if (result) {
			Common::strlcpy(buffer, path, sizeof(buffer));
			Common::strlcat(buffer, ".anj", sizeof(buffer));
			result = api->loadBinary(_e3dScene, buffer) ? 1 : 0;

			if (result) {
				static const char *const scripts[] = { ".mat", ".spr", ".seq", ".col" };

				for (int i = 0; i < 4; i++) {
					Common::strlcpy(buffer, path, sizeof(buffer));
					Common::strlcat(buffer, scripts[i], sizeof(buffer));
					api->loadScriptFile(_e3dScene, buffer);
					_e3dScene->_namePrefix[0] = 0;
				}

				if ((skipMask & 1) == 0) {
					Common::strlcpy(buffer, path, sizeof(buffer));
					Common::strlcat(buffer, ".scn", sizeof(buffer));
					api->loadScriptFile(_e3dScene, buffer);
					_e3dScene->_namePrefix[0] = 0;
				}

				Common::strlcpy(buffer, path, sizeof(buffer));
				Common::strlcat(buffer, ".shd", sizeof(buffer));
				api->loadScriptFile(_e3dScene, buffer);
				_e3dScene->_namePrefix[0] = 0;
				Common::strlcpy(buffer, path, sizeof(buffer));
				Common::strlcat(buffer, ".lit", sizeof(buffer));
				api->loadScriptFile(_e3dScene, buffer);
				_e3dScene->_namePrefix[0] = 0;

				if ((skipMask & 2) == 0) {
					Common::strlcpy(buffer, path, sizeof(buffer));
					Common::strlcat(buffer, ".par", sizeof(buffer));
					api->loadScriptFile(_e3dScene, buffer);
					_e3dScene->_namePrefix[0] = 0;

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

	if ((scumm_stricmp(extension, ".p3d") != 0 && scumm_stricmp(extension, ".anj") != 0) || (result = api->loadBinary(_e3dScene, path) ? 1 : 0) != 0) {
		if (scumm_stricmp(extension, ".mat") == 0 || scumm_stricmp(extension, ".scr") == 0 || scumm_stricmp(extension, ".spr") == 0 || scumm_stricmp(extension, ".seq") == 0 || scumm_stricmp(extension, ".col") == 0 || scumm_stricmp(extension, ".lit") == 0 || scumm_stricmp(extension, ".scn") == 0 || scumm_stricmp(extension, ".pil") == 0 || scumm_stricmp(extension, ".shd") == 0 || scumm_stricmp(extension, ".par") == 0) {
			result = api->loadScriptFile(_e3dScene, path) ? 1 : 0;

			if (!result) {
				return result;
			}

			_e3dScene->_namePrefix[0] = 0;
		}

		return 1;
	}

	return result;
}

bool Scene::runScript(const char *text) {
	return _engine->_lucifer->_api->runScript(_e3dScene, text, nullptr) != 0;
}

bool Scene::resetParticles() {
	return runScript("ResetParticles");
}

int Scene::makeCurrent() {
	_engine->_lucifer->_currentScene = this;

	return 1;
}

int Scene::setViewport(float x0, float y0, float x1, float y1) {
	float rect[4];

	rect[0] = x0;
	rect[1] = y0;
	rect[2] = x1;
	rect[3] = y1;

	return _engine->_lucifer->_api->setViewport(_e3dScene, rect);
}

void Scene::setCamera(Entity *entity) {
	if (!entity) {
		return;
	}

	Lucifer *lucifer = _engine->_lucifer;
	char *entityName = entity->getName();
	E3d::Camera *camera = nullptr;
	E3d::ObjectNode *node = _e3dScene->_cameras.head;

	while (node) {
		if (scumm_stricmp(entityName, node->_name) == 0) {
			camera = static_cast<E3d::Camera *>(node);
			break;
		}

		node = node->_nextLink;
	}

	if (!camera) {
		E3d::ObjectNode *partNode = entity->_dllObject->_parts.head;

		while (partNode) {
			E3d::BodyPart *part = static_cast<E3d::BodyPart *>(partNode);

			if (part->_kindTag == E3d::kTagCamera) {
				camera = static_cast<E3d::Camera *>(part->_object);
			}

			partNode = part->_nextLink;
		}
	}

	if (camera) {
		lucifer->_api->selectCamera(_e3dScene, camera->_name);
		lucifer->_currentSceneCameraBody = camera;
		lucifer->_currentSceneCameraEntity = entity;
	}
}

E3d::ParticleSystem *Scene::findParticlesByName(const char *particleName) {
	E3d::ObjectNode *node = _e3dScene->_particleSystems.head;

	if (!node) {
		return nullptr;
	}

	while (scumm_stricmp(particleName, node->_name) != 0) {
		node = node->_nextLink;

		if (!node) {
			return nullptr;
		}
	}

	return static_cast<E3d::ParticleSystem *>(node);
}

E3d::Vec3 *Scene::findPhysicsForce(const char *forceName) {
	E3d::Force *force = static_cast<E3d::Force *>(_e3dScene->_physicsEnv->_forces.find(forceName, E3d::kListString));

	if (force) {
		return &force->_position;
	}

	_engine->_debugLog->logError("Cant find Phisic Force %s", forceName);

	return nullptr;
}

Entity *Scene::createObject(E3d::Body *source, const char *prefix, const char *newName) {
	E3d::Body *created = _engine->_lucifer->_api->cloneBody(_e3dScene, source, nullptr, const_cast<char *>(prefix));
	Entity *entity = new Entity(created, &_entities, _engine);

	if (newName) {
		Common::strlcpy(entity->getName(), newName, sizeof(created->_name));
	}

	_entities.add(entity);

	return entity;
}

int Scene::initLayerList() {
	Lucifer *lucifer = g_engine->_lucifer;

	lucifer->_layerListCount = 0;
	lucifer->_layerListTail = nullptr;
	lucifer->_layerListHead = nullptr;

	return 0;
}

Layer *Scene::getLayer(const char *name, int kind, Layer **slot) {
	E3d::E3dApi *api = _engine->_lucifer->_api;
	Lucifer *lucifer = _engine->_lucifer;
	Layer *layer = nullptr;

	switch (kind) {
	case 8: {
		E3d::Material *material = api->findMaterial(_e3dScene, name);

		if (!material) {
			return nullptr;
		}

		layer = new Layer(material, 1, _engine);
		break;
	}

	case 9: {
		E3d::Pixmap *pixmap = api->findPixmap(_e3dScene, name);

		if (!pixmap) {
			return nullptr;
		}

		layer = new Layer(pixmap, 3, _engine);
		break;
	}

	case 10: {
		E3d::Pixmap *pixmap = api->findPixmap(_e3dScene, name);

		if (!pixmap) {
			return nullptr;
		}

		memset(pixmap->pipeline, 0, sizeof(pixmap->pipeline));
		pixmap->_flags |= 0x80;
		pixmap->layer.pixmap = pixmap->_target;
		pixmap->layer.renderInterface = _e3dScene->_selectedRenderInterface;
		pixmap->layer.mode = 3;
		pixmap->layer.rectB._x = 0.0f;
		pixmap->layer.rectB._y = 0.0f;
		pixmap->layer.rectB._z = 1.0f;
		pixmap->layer.rectB._w = 1.0f;
		pixmap->layer.rectA._x = 0.0f;
		pixmap->layer.rectA._y = 0.0f;
		pixmap->layer.rectA._z = 1.0f;
		pixmap->layer.rectA._w = 1.0f;
		layer = new Layer(pixmap, 3, _engine);
		break;
	}

	default:
		break;
	}

	LayerListNode *node = new LayerListNode();

	node->name[0] = 0;
	node->next = nullptr;
	node->prev = nullptr;
	node->layer = layer;
	node->slot = slot;

	if (lucifer->_layerListHead) {
		lucifer->_layerListTail->next = node;
		node->prev = lucifer->_layerListTail;
		node->next = nullptr;
		lucifer->_layerListTail = node;
		++lucifer->_layerListCount;
	} else {
		lucifer->_layerListHead = node;
		lucifer->_layerListTail = node;
		node->next = nullptr;
		node->prev = nullptr;
		lucifer->_layerListCount = 1;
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

	for (int32 i = 0; i < sprite->_vertexCount; i++) {
		memcpy(reinterpret_cast<uint8 *>(sprite->_vertices) + vertexOffset, reinterpret_cast<uint8 *>(source->_vertices) + vertexOffset, 12);

		if (sprite->_lightAccumulators) {
			memcpy(reinterpret_cast<uint8 *>(sprite->_lightAccumulators) + lightOffset, reinterpret_cast<uint8 *>(source->_lightAccumulators) + lightOffset, 16);
		}

		vertexOffset += 12;
		lightOffset += 16;
	}

	int32 faceOffset = 0;
	int32 uvOffset = 0;

	for (int32 i = 0; i < sprite->_faceCount; i++) {
		memcpy(reinterpret_cast<uint8 *>(sprite->_faceVertexIndices) + faceOffset, reinterpret_cast<uint8 *>(source->_faceVertexIndices) + faceOffset, 6);

		if (source->_faceUvs) {
			memcpy(reinterpret_cast<uint8 *>(sprite->_faceUvs) + uvOffset, reinterpret_cast<uint8 *>(source->_faceUvs) + uvOffset, 24);
		}

		faceOffset += 6;
		uvOffset += 24;
	}

	sprite->_position->_x = source->_position->_x;
	sprite->_position->_y = source->_position->_y;
	sprite->_position->_z = source->_position->_z;
	memcpy(sprite->_rotation, source->_rotation, sizeof(E3d::Matrix3));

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
	E3d::Mesh *result = _engine->_lucifer->_api->createMesh(_e3dScene, name, vertices, triangles, groups);

	if (result) {
		return wrapBody(name);
	}

	return nullptr;
}

int Scene::getBodySizes(const char *meshName, int *vertices, int *triangles, int *groups) {
	E3d::ObjectNode *node = _e3dScene->_meshes.head;

	if (!node) {
		return 0;
	}

	while (scumm_stricmp(meshName, node->_name) != 0) {
		node = node->_nextLink;

		if (!node) {
			return 0;
		}
	}

	E3d::Mesh *mesh = static_cast<E3d::Mesh *>(node);

	if (vertices) {
		*vertices = mesh->_vertexCount;
	}

	if (triangles) {
		*triangles = mesh->_faceCount;
	}

	if (groups) {
		*groups = mesh->_groupCount;
	}

	return 1;
}

BodyHandle *Scene::wrapBody(const char *meshName) {
	E3d::ObjectNode *node = _e3dScene->_meshes.head;

	if (!node) {
		return nullptr;
	}

	while (scumm_stricmp(meshName, node->_name) != 0) {
		node = node->_nextLink;

		if (!node) {
			return nullptr;
		}
	}

	E3d::Mesh *mesh = static_cast<E3d::Mesh *>(node);

	_entities.beginIterate(0, 0);

	Entity *entity = _entities.next();

	while (entity && entity->getChildPayload(meshName) != mesh) {
		entity = _entities.next();
	}

	if (!entity) {
		E3d::Body *body = _engine->_lucifer->_api->createBody(_e3dScene, mesh);

		entity = new Entity(body, &_entities, _engine);
		_entities.addNoCheck(entity);
		show(entity, 0);
	}

	return new BodyHandle(_e3dScene, mesh, entity, _engine);
}

Lucifer::Lucifer(ZeroComicoEngine *owner) {
	_scriptPath[0] = 0;
	_engineDllPath[0] = 0;
	_targetFrameRate = 0.0f;
	_api = nullptr;
	_engine = owner;
	_luciferVerboseLogFlag = 0;
	_luciferLogsEnabled = 0;
	_startScriptText = nullptr;
	_engineVersionText[0] = 0;
	_displayDeviceList = nullptr;
	_displayDeviceCount = 0;
	_displayObject = nullptr;
	_renderContext = nullptr;
	_displayOpened = 0;
	_enabled3D = 1;
	_timeScale = -1.0f;
	_lastRunningTimeScale = 70.0f;
	_keyboardState = nullptr;
	_debugKeyCallback = nullptr;
	_displayWidth = 0;
	_displayHeight = 0;
	_displayPitch = 0;
	_displayBytesPerPixel = 0;
	memset(&_displayFormat, 0, sizeof(_displayFormat));
	_lastCharacter = 0;
	_showFps = 0;
	_showPressedKeys = 0;
	_showVersion = 0;
	_framesPerSecond = 0.0f;
	_screenshotCounter = 0;
	_currentScene = nullptr;
	_currentSceneCameraBody = nullptr;
	_currentSceneCameraEntity = nullptr;
	_pumpEventsFlag = 0;
	_layerListHead = nullptr;
	_layerListTail = nullptr;
	_layerListCount = 0;
}

int Lucifer::loadEngine() {
	Common::strlcpy(_scriptPath, " ", sizeof(_scriptPath));
	_luciferVerboseLogFlag = 0;
	_luciferLogsEnabled = 0;
	Common::strlcpy(_engineDllPath, "japotek3d.dll", sizeof(_engineDllPath));
	_startScriptText = _scriptPath;
	_targetFrameRate = 70.0f;
	_engine->_frameTiming->calibrateCpuFrequency();
	readConfig("lucifer.cfg", 0);
	readConfig("c:\\lucifer.cfg", 0);
	_engine->_frameTiming->setTargetRate(_targetFrameRate);
	_api->begin(nullptr);
	Common::strlcpy(_engineVersionText, _api->init(nullptr), sizeof(_engineVersionText));
	_displayDeviceList = _api->getDeviceList(&_displayDeviceCount);
	_engine->_debugLog->setDebugEnabled(_luciferLogsEnabled);
	_engine->_debugLog->setErrorEnabled(_luciferLogsEnabled);
	_engine->_debugLog->setWarningEnabled(_luciferLogsEnabled);

	return _api->setVerbose(_luciferVerboseLogFlag);
}

int Lucifer::readConfig(const char *text, int fromMemory) {
	TextStream stream(_engine->_textContext);
	char token[TextStream::kTokenBufferSize];

	if (fromMemory) {
		stream.openMemory(text, -1);
	} else if (!stream.openFile(text)) {
		return 0;
	}

	while (stream.getToken(0, token) >= 0) {
		if (scumm_stricmp(token, "rundll:") == 0) {
			if (stream.getToken(0, token) >= 0) {
				Common::strlcpy(_engineDllPath, token, sizeof(_engineDllPath));
			}
		} else if (scumm_stricmp(token, "script:") == 0) {
			if (stream.getToken(0, token) >= 0) {
				Common::strlcpy(_scriptPath, token, sizeof(_scriptPath));
			}
		} else if (scumm_stricmp(token, "logs") == 0) {
			_luciferLogsEnabled = 1;
		} else if (scumm_stricmp(token, "nologs") == 0) {
			_luciferLogsEnabled = 0;
		} else if (scumm_stricmp(token, "extralogs") == 0) {
			_luciferVerboseLogFlag = 1;
		} else if (scumm_stricmp(token, "noextralogs") == 0) {
			_luciferVerboseLogFlag = 0;
		} else if (scumm_stricmp(token, "fps:") == 0) {
			stream.readFloat(&_targetFrameRate, 0);
		} else if (scumm_stricmp(token, "end.") == 0) {
			break;
		}
	}

	stream.close();

	return 1;
}

int Lucifer::setProgressCounter(int *counter) {
	return _api->setProgressCounter(counter);
}

int Lucifer::setLogFlags(int flags) {
	_api->setLogFlags(flags);
	_engine->_debugLog->setDebugEnabled(flags);
	_engine->_debugLog->setErrorEnabled(flags);

	return _engine->_debugLog->setWarningEnabled(flags);
}

void Lucifer::setTimeScale(float scale) {
	_engine->_frameTiming->setTargetRate(scale);
	_timeScale = scale;

	if (scale == 0.0f) {
		_engine->_frameTiming->_timeFrozenFlag = 1;
	} else {
		_engine->_frameTiming->_timeFrozenFlag = 0;
		_lastRunningTimeScale = scale;
	}
}

int Lucifer::readKeyboard(uint8 *buffer) {
	int result = _api->readKeyboard(buffer) ? 1 : 0;

	if (buffer[54] && buffer[38] && buffer[42]) {
		bool secondKeyUp = buffer[2] == 0;

		buffer[38] = 0;
		buffer[54] = 0;

		if (!secondKeyUp) {
			buffer[2] = 0;
			_showFps ^= 1;
		}

		if (buffer[3]) {
			buffer[3] = 0;
			_showPressedKeys ^= 1;
		}

		if (buffer[4]) {
			buffer[4] = 0;
			_showVersion ^= 1;
		}

		if (buffer[6]) {
			buffer[6] = 0;

			float savedScale = _lastRunningTimeScale;

			setTimeScale(0.0f);

			if (_debugKeyCallback) {
				_debugKeyCallback();
			}

			setTimeScale(savedScale);
		}
	}

	_keyboardState = buffer;

	return result;
}

int Lucifer::anyKeyDown(uint8 *buffer) {
	uint8 localState[256];
	uint8 *state = buffer;

	if (!state) {
		if (!_keyboardState) {
			readKeyboard(localState);
			_keyboardState = nullptr;
			state = localState;
		} else {
			state = _keyboardState;
		}
	}

	int result = 0;

	for (int i = 0; i < 64; i++) {
		result += (int)(READ_LE_UINT32(state + 4 * i) & 0x80808080);
	}

	return result;
}

int Lucifer::getLastChar() {
	return _lastCharacter;
}

int Lucifer::setDataRoot(const char *path) {
	_api->_paths.setBasePath(path);
	_api->setDataRoot(path);

	return 1;
}

int Lucifer::changeDirectory(const char *path) {
	_api->_paths.changeDirectory(path);

	return 1;
}

int Lucifer::setQuitCallback(void (*callback)()) {
	return _api->setQuitCallback(callback);
}

E3d::DeviceRecord *Lucifer::getDisplaySize(int *count) {
	*count = _displayDeviceCount;

	return _displayDeviceList;
}

int Lucifer::openDisplayFromList(int deviceIndex, int modeIndex) {
	int width;
	int height;
	int bits;

	_renderContext = _api->selectDevice(deviceIndex);
	sscanf(_displayDeviceList[deviceIndex].modeStrings[modeIndex], "%d %d %d", &width, &height, &bits);
	_engine->_debugLog->logError("Lucifer: opening %dx%dx%d display", width, height, bits);
	_displayObject = _api->open(width, height, bits, nullptr);

	if (_displayObject) {
		_displayObject->clear();
		_displayObject->present(0);
		_displayObject->clear();
		_displayObject->present(0);
		_renderContext->setState(6, 0, 0, 0, 0);
		_displayOpened = 1;
		_displayWidth = _displayObject->_width;
		_displayHeight = _displayObject->_height;
		_displayPitch = _displayObject->_pitch;
		_displayFormat = _displayObject->_format;
		_displayBytesPerPixel = _displayObject->_format._bytesPerPixel;

		return 1;
	}

	return 0;
}

int Lucifer::openDisplay(int deviceIndex, int width, int height, int bits) {
	_renderContext = _api->selectDevice(deviceIndex);
	_displayObject = _api->open(width, height, bits, nullptr);

	if (_displayObject) {
		_displayObject->clear();
		_displayObject->present(0);
		_displayObject->clear();
		_displayObject->present(0);
		_renderContext->setState(6, 0, 0, 0, 0);
		_displayOpened = 1;
		_displayWidth = _displayObject->_width;
		_displayHeight = _displayObject->_height;

		return 1;
	}

	return 0;
}

int Lucifer::resizeDisplay(int width, int height) {
	if (!_displayOpened || !_api->resizeDisplay(width, height)) {
		return 0;
	}

	_displayObject->clear();
	_displayObject->present(0);
	_displayObject->clear();
	_displayObject->present(0);
	_displayWidth = _displayObject->_width;
	_displayHeight = _displayObject->_height;

	for (LayerListNode *node = _layerListHead; node; node = node->next) {
		if (node->layer) {
			node->layer->refreshSize();
		}
	}

	if (_currentScene) {
		_currentScene->setViewport(0.0f, 0.0f, 100.0f, 100.0f);
	}

	return 1;
}

int Lucifer::closeDisplay() {
	Scene *scene = _currentScene;

	if (scene) {
		delete scene;
		_currentScene = nullptr;
	}

	int result = _displayOpened;

	if (_displayOpened) {
		_api->shutdownScenes();
		_api->closeDisplay();
		_displayOpened = 0;
		writeReport("c:\\work_code\\debug\\close_lucifer_report.txt");
	}

	return result;
}

int Lucifer::pollInput(int *lastCharCode, int *lastKeyCode, int *mouseX, int *mouseY, int *buttonLeft, int *buttonRight) {
	_api->getMousePosition(mouseX, mouseY);
	_api->getMouseButtons(buttonLeft, buttonRight);

	int result = _api->pollInput(lastCharCode, lastKeyCode) ? 1 : 0;

	if (_pumpEventsFlag) {
		return _api->pollMessage();
	}

	return result;
}

int Lucifer::pumpEvents() {
	Common::Event event;

	while (g_system->getEventManager()->pollEvent(event)) {
		_api->dispatchEvent(event);
	}

	return _api->isRunning();
}

int Lucifer::presentDisplay() {
	return _api->presentDisplay();
}

void Lucifer::beginFrame(int timeFrozen) {
	if (_renderContext) {
		_engine->_frameTiming->_timeFrozenFlag = timeFrozen;
		_api->beginFrame(_renderContext);
		_engine->_frameTiming->_frameDelta = _engine->_frameTiming->getFrameDelta();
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

	if ((_engine->_frameTiming->_timeFrozenFlag & 1) != 0) {
		_engine->_frameTiming->_frameDelta = 1.0;
	}

	Scene *scene = _currentScene;

	scene->_e3dScene->_activeMeshList = &scene->_shownBodies;
	scene->_e3dScene->_activeBodyList = &scene->_shownObjects;

	float time = (float)_engine->_frameTiming->_frameDelta;

	_api->stepSceneTimed(scene->_e3dScene, &callbacks, time);

	if (_showFps) {
		_framesPerSecond = (float)_engine->_frameTiming->getFramesPerSecond();
	}
}

int Lucifer::prepareView(Scene *scene) {
	scene->_e3dScene->_activeMeshList = &scene->_shownBodies;
	scene->_e3dScene->_activeBodyList = &scene->_shownObjects;

	return _api->prepareView(scene->_e3dScene);
}

int Lucifer::drawScene(Scene *scene) {
	return _api->drawScene(scene->_e3dScene);
}

int Lucifer::endScene() {
	if (_renderContext) {
		return _api->endScene(_renderContext);
	}

	return 0;
}

int Lucifer::drawBackPixmaps(Scene *scene) {
	return _api->drawBackPixmaps(scene->_e3dScene);
}

int Lucifer::drawFrontPixmaps(Scene *scene) {
	return _api->drawFrontPixmaps(scene->_e3dScene);
}

int Lucifer::stepPhysics(Scene *scene) {
	return _api->stepPhysics(scene->_e3dScene, 0xFFFF);
}

int Lucifer::renderFrame() {
	Scene *scene = _currentScene;

	scene->_e3dScene->_activeMeshList = &scene->_shownBodies;
	scene->_e3dScene->_activeBodyList = &scene->_shownObjects;
	_api->renderFrame(scene->_e3dScene);

	if (_renderContext) {
		return _api->endScene(_renderContext);
	}

	return 0;
}

int Lucifer::endFrame() {
	_engine->_textOverlay->setupDraw(0, -1);

	if (_showVersion) {
		_engine->_textOverlay->drawText(2.0f, 1.0f, 0xFF0000, "Ver: %s", _engineVersionText);
	}

	if (_showFps) {
		_engine->_textOverlay->drawText(2.0f, 30.0f, 0xFF0000, "FPS: %2.2f", (double)_framesPerSecond);
	}

	if (_showPressedKeys && _keyboardState) {
		float lineY = 35.0f;

		for (int i = 0; i < 256; i++) {
			if ((int8)_keyboardState[i] < 0) {
				lineY = lineY + 5.0f;
				_engine->_textOverlay->drawText(0.0f, lineY, 0xFF0000, "key %d", i);
			}
		}
	}

	_engine->_textOverlay->drawLogLines();

	if (_renderContext) {
		return _api->endFrame(_renderContext);
	}

	return 0;
}

int Lucifer::saveScreenshotNumbered(const char *name, int number) {
	char baseName[256];
	char fileName[256];

	Common::strlcpy(baseName, _api->_paths.replaceExtension(name, nullptr), sizeof(baseName));

	if (number >= 0) {
		_screenshotCounter = number;
	}

	snprintf(fileName, sizeof(fileName), "%s_%04d.tga", baseName, _screenshotCounter);

	uint8 *pixels = _displayObject->lock(1);

	if (!E3d::ImageLoader::saveTga(_api, fileName, _displayObject->_width, _displayObject->_height, &_displayObject->_format, pixels, _displayObject->_pitch, 24)) {
		_engine->_debugLog->fatalError("Error writing image %s", fileName);
	}

	int result = _displayObject->unlock(0);

	++_screenshotCounter;

	return result;
}

int Lucifer::setCharHook(void (*hook)(int *character)) {
	_api->setCharHook(hook);

	return 1;
}

void Lucifer::writeReport(const char *path) {
}

} // End of namespace ZeroComico

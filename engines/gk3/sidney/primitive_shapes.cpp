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

#include "gk3/gk3.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/primitives.h"

namespace Gk3 {

SidneyGrid::SidneyGrid() : _gridType(0), _size(32), _divisions(2), _center(0, 0), _rotation(0) {
	ClassInfo::registerObject("SidneyGrid", this);
	_primitiveType = kTypeGrid;
}

SidneyGrid::SidneyGrid(int dynamicCtor) : SidneyPrimitive(dynamicCtor), _gridType(0), _size(0), _divisions(0), _center(0, 0), _rotation(0) {
	ClassInfo::registerObject("SidneyGrid", this);
}

SidneyGrid::~SidneyGrid() {
	ClassInfo::unregisterObject("SidneyGrid", this);
}

ClassInfo *SidneyGrid::initClassInfo() {
	static const char *const parents[] = {"SidneyPrimitive"};

	return new ClassInfo("SidneyGrid", 1, 76, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyGrid::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyGrid::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyGrid::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyGrid", kInstanceKindHeap);
}

void SidneyGrid::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyGrid *SidneyGrid::createInstance() {
	return new SidneyGrid(0);
}

void SidneyGrid::serializeFieldsCallback(SidneyGrid *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyGrid::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mGridType", &_gridType, &defaultZero);
	Persist::persistValue(persist, "mSize", &_size, &defaultZero);
	Persist::persistValue(persist, "mDivisions", &_divisions, &defaultZero);
	Persist::persistPointWithDefault(persist, "mCenter", &_center.x);
	Persist::persistValue(persist, "mRotationValue", &_rotation, &defaultZero);
}

bool SidneyGrid::isPoint() {
	return false;
}

bool SidneyGrid::isLine() {
	return false;
}

bool SidneyGrid::isCircle() {
	return false;
}

bool SidneyGrid::isSquare() {
	return false;
}

bool SidneyGrid::isGrid() {
	return true;
}

bool SidneyGrid::isHexagram() {
	return false;
}

bool SidneyGrid::containsPoint(const Point *point) {
	Vec2 testPoint;
	Vec2 polygon[4];
	double half = (double)_size * 0.5;
	double centerX = (double)_center.x;
	double centerY = (double)_center.y;

	testPoint.x = (float)point->x;
	testPoint.y = (float)point->y;
	polygon[0].x = (float)(centerX - half);
	polygon[0].y = (float)(centerY - half);
	polygon[1].x = (float)(centerX + half);
	polygon[1].y = (float)(centerY - half);
	polygon[2].x = (float)(centerX + half);
	polygon[2].y = (float)(half + centerY);
	polygon[3].x = (float)(centerX - half);
	polygon[3].y = (float)(half + centerY);
	rotatePoints(polygon, _center.x, _center.y, _rotation, 4);
	return Gk3Engine::pointInPolygon2D(&testPoint, polygon, 4);
}

void SidneyGrid::setGrid(int32 centerX, int32 centerY, int32 size, int32 divisions, int gridType) {
	_center.x = centerX;
	_center.y = centerY;
	_size = size;
	_divisions = divisions;
	_gridType = gridType;
}

void SidneyGrid::setRotation(int rotation) {
	_rotation = rotation;
}

void SidneyGrid::draw(GSurface *surface, int collisionPass, int selected) {
	int32 penWidth = 2;
	uint32 pixel;

	if (collisionPass) {
		pixel = _collisionColor;
	} else if (_locked) {
		pixel = colorRefToPixel(surface, 0x707070);
	} else if (selected) {
		pixel = colorRefToPixel(surface, 1644825);
		penWidth = 3;
	} else {
		pixel = colorRefToPixel(surface, _color);
	}

	if (_scale == 0) {
		warning("SidneyGrid::draw(): the scale is zero");
		return;
	}

	Vec2 corners[4];
	double half = (double)_size * 0.5;
	double centerX = (double)_center.x;
	double centerY = (double)_center.y;

	corners[0].x = (float)(centerX - half);
	corners[0].y = (float)(centerY - half);
	corners[1].x = (float)(centerX + half);
	corners[1].y = (float)(centerY - half);
	corners[2].x = (float)(centerX + half);
	corners[2].y = (float)(half + centerY);
	corners[3].x = (float)(centerX - half);
	corners[3].y = (float)(half + centerY);
	rotatePoints(corners, _center.x, _center.y, _rotation, 4);

	for (int32 i = 0; i < 4; i++) {
		corners[i].x = (float)(((double)_origin.x + (double)corners[i].x) / (double)_scale);
		corners[i].y = (float)(((double)_origin.y + (double)corners[i].y) / (double)_scale);
	}

	float stepY = (float)((double)(corners[1].y - corners[0].y) / (double)_divisions);
	float stepX = (float)((double)(corners[1].x - corners[0].x) / (double)_divisions);
	float startX = corners[0].x;
	float startY = corners[0].y;
	float endX = corners[3].x;
	float endY = corners[3].y;

	for (int32 line = 0; line <= _divisions; line++) {
		drawLine(surface, (int32)startX, (int32)startY, (int32)endX, (int32)endY, pixel, penWidth);
		startX = startX + stepX;
		startY = startY + stepY;
		endX = endX + stepX;
		endY = endY + stepY;
	}

	stepY = (float)((double)(corners[0].y - corners[3].y) / (double)_divisions);
	stepX = (float)((double)(corners[0].x - corners[3].x) / (double)_divisions);
	startX = corners[3].x;
	startY = corners[3].y;
	endX = corners[2].x;
	endY = corners[2].y;

	for (int32 line = 0; line <= _divisions; line++) {
		drawLine(surface, (int32)startX, (int32)startY, (int32)endX, (int32)endY, pixel, penWidth);
		startX = startX + stepX;
		startY = startY + stepY;
		endX = endX + stepX;
		endY = endY + stepY;
	}
}

SidneyHexagram::SidneyHexagram() : SidneyPrimitive(), _centerX(0), _centerY(0), _size(10), _rotationValue(0) {
	ClassInfo::registerObject("SidneyHexagram", this);
	_primitiveType = kTypeHexagram;
}

SidneyHexagram::SidneyHexagram(int dynamicCtor) : SidneyPrimitive(dynamicCtor), _centerX(0), _centerY(0), _size(0), _rotationValue(0) {
	ClassInfo::registerObject("SidneyHexagram", this);
}

SidneyHexagram::~SidneyHexagram() {
	ClassInfo::unregisterObject("SidneyHexagram", this);
}

ClassInfo *SidneyHexagram::initClassInfo() {
	static const char *const parents[] = {"SidneyPrimitive"};

	return new ClassInfo("SidneyHexagram", 1, 68, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyHexagram::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyHexagram::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyHexagram::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyHexagram", kInstanceKindHeap);
}

void SidneyHexagram::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyHexagram *SidneyHexagram::createInstance() {
	return new SidneyHexagram(0);
}

void SidneyHexagram::serializeFieldsCallback(SidneyHexagram *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyHexagram::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "centerX", &_centerX, &defaultZero);
	Persist::persistValue(persist, "centerY", &_centerY, &defaultZero);
	Persist::persistValue(persist, "size", &_size, &defaultZero);
	Persist::persistValue(persist, "rotationValue", &_rotationValue, &defaultZero);
}

bool SidneyHexagram::isPoint() {
	return false;
}

bool SidneyHexagram::isLine() {
	return false;
}

bool SidneyHexagram::isCircle() {
	return false;
}

bool SidneyHexagram::isGrid() {
	return false;
}

bool SidneyHexagram::isSquare() {
	return false;
}

bool SidneyHexagram::isHexagram() {
	return true;
}

Point *SidneyHexagram::getPosition(Point *result) {
	result->x = _centerX;
	result->y = _centerY;
	return result;
}

bool SidneyHexagram::containsPoint(const Point *point) {
	Vec2 target;
	Vec2 firstA;
	Vec2 firstB;
	Vec2 firstC;
	Vec2 secondA;
	Vec2 secondB;
	Vec2 secondC;

	target.x = (float)point->x;
	target.y = (float)point->y;
	firstA.x = (float)_centerX;
	firstA.y = (float)(_centerY - 4 * _size);
	rotatePoints(&firstA, _centerX, _centerY, _rotationValue, 1);
	firstB = firstA;
	rotatePoints(&firstB, _centerX, _centerY, 120, 1);
	firstC = firstB;
	rotatePoints(&firstC, _centerX, _centerY, 120, 1);
	secondA = firstA;
	rotatePoints(&secondA, _centerX, _centerY, 60, 1);
	secondB = secondA;
	rotatePoints(&secondB, _centerX, _centerY, 120, 1);
	secondC = secondB;
	rotatePoints(&secondC, _centerX, _centerY, 120, 1);

	if (Gk3Engine::pointInTriangle2D(&target, &firstA, &firstB, &firstC))
		return true;

	return Gk3Engine::pointInTriangle2D(&target, &secondA, &secondB, &secondC);
}

void SidneyHexagram::draw(GSurface *surface, int collisionPass, int selected) {
	int32 penWidth = 2;
	uint32 pixel;

	if (collisionPass) {
		pixel = _collisionColor;
		penWidth = 5;
	} else if (_locked) {
		pixel = colorRefToPixel(surface, 16711680);
	} else if (selected) {
		pixel = colorRefToPixel(surface, 1644825);
		penWidth = 3;
	} else {
		pixel = colorRefToPixel(surface, _color);
	}

	if (_scale == 0) {
		warning("SidneyHexagram::draw(): zero scale");
		return;
	}

	int32 scaledX = _centerX / _scale;
	int32 scaledY = _centerY / _scale;
	Vec2 corner;

	corner.x = (float)scaledX;
	corner.y = (float)((double)(_centerY - 4 * _size) / (double)_scale);
	rotatePoints(&corner, scaledX, scaledY, _rotationValue, 1);

	int32 previousX = (int32)((double)_origin.x + corner.x);
	int32 previousY = (int32)((double)_origin.y + corner.y);

	for (int32 index = 0; index < 3; index++) {
		rotatePoints(&corner, scaledX, scaledY, 120, 1);

		int32 currentX = (int32)((double)_origin.x + corner.x);
		int32 currentY = (int32)((double)_origin.y + corner.y);

		drawLine(surface, previousX, previousY, currentX, currentY, pixel, penWidth);
		previousX = currentX;
		previousY = currentY;
	}

	rotatePoints(&corner, scaledX, scaledY, 60, 1);
	previousX = (int32)((double)_origin.x + corner.x);
	previousY = (int32)((double)_origin.y + corner.y);

	for (int32 index = 0; index < 3; index++) {
		rotatePoints(&corner, scaledX, scaledY, 120, 1);

		int32 currentX = (int32)((double)_origin.x + corner.x);
		int32 currentY = (int32)((double)_origin.y + corner.y);

		drawLine(surface, previousX, previousY, currentX, currentY, pixel, penWidth);
		previousX = currentX;
		previousY = currentY;
	}
}

void SidneyHexagram::setHexagram(int32 centerX, int32 centerY, int32 size) {
	_centerX = centerX;
	_centerY = centerY;
	_size = size;
}

void SidneyHexagram::setPosition(int32 x, int32 y) {
	_centerX = x;
	_centerY = y;
}

void SidneyHexagram::setPosition(const Point *point) {
	_centerX = point->x;
	_centerY = point->y;
}

void SidneyHexagram::moveBy(int32 deltaX, int32 deltaY) {
	_centerX += deltaX;
	_centerY += deltaY;
}

void SidneyHexagram::setRotation(int32 rotation) {
	_rotationValue = rotation;
}

SidneyLine::SidneyLine() : SidneyPrimitive(), _startX(0), _startY(0), _endX(0), _endY(0) {
	ClassInfo::registerObject("SidneyLine", this);
	_primitiveType = kTypeLine;
}

SidneyLine::SidneyLine(int dynamicCtor) : SidneyPrimitive(dynamicCtor), _startX(0), _startY(0), _endX(0), _endY(0) {
	ClassInfo::registerObject("SidneyLine", this);
}

SidneyLine::~SidneyLine() {
	ClassInfo::unregisterObject("SidneyLine", this);
}

ClassInfo *SidneyLine::initClassInfo() {
	static const char *const parents[] = {"SidneyPrimitive"};

	return new ClassInfo("SidneyLine", 1, 68, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyLine::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyLine::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyLine::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyLine", kInstanceKindHeap);
}

void SidneyLine::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyLine *SidneyLine::createInstance() {
	return new SidneyLine(0);
}

void SidneyLine::serializeFieldsCallback(SidneyLine *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyLine::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "startX", &_startX, &defaultZero);
	Persist::persistValue(persist, "startY", &_startY, &defaultZero);
	Persist::persistValue(persist, "endX", &_endX, &defaultZero);
	Persist::persistValue(persist, "endY", &_endY, &defaultZero);
}

bool SidneyLine::isPoint() {
	return false;
}

bool SidneyLine::isLine() {
	return true;
}

bool SidneyLine::isCircle() {
	return false;
}

bool SidneyLine::isSquare() {
	return false;
}

bool SidneyLine::isGrid() {
	return false;
}

bool SidneyLine::isHexagram() {
	return false;
}

bool SidneyLine::containsPoint(const Point *point) {
	return false;
}

void SidneyLine::draw(GSurface *surface, int collisionPass, int selected) {
	int32 penWidth = 0;
	uint32 pixel;

	if (collisionPass) {
		pixel = _collisionColor;
	} else if (_locked) {
		pixel = colorRefToPixel(surface, 986895);
		penWidth = 2;
	} else if (selected) {
		pixel = colorRefToPixel(surface, 1644825);
		penWidth = 3;
	} else {
		pixel = colorRefToPixel(surface, _color);
	}

	if (_scale == 0) {
		warning("SidneyLine::draw(): zero scale");
		return;
	}

	drawLine(surface, _origin.x + _startX / _scale, _origin.y + _startY / _scale, _origin.x + _endX / _scale, _origin.y + _endY / _scale, pixel, penWidth);
}

void SidneyLine::setEndPoints(const Point *start, const Point *end) {
	_startX = start->x;
	_startY = start->y;
	_endX = end->x;
	_endY = end->y;
}

} // End of namespace Gk3

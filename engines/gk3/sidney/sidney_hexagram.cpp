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
#include "gk3/sidney/sidney_hexagram.h"

namespace Gk3 {

SidneyHexagram::SidneyHexagram() : SidneyPrimitive(), _centerX(0), _centerY(0), _size(10), _rotationValue(0) {
	_primitiveType = kTypeHexagram;
}

SidneyHexagram::SidneyHexagram(int dynamicCtor) : SidneyPrimitive(dynamicCtor), _centerX(0), _centerY(0), _size(0), _rotationValue(0) {
}

SidneyHexagram::~SidneyHexagram() {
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

} // End of namespace Gk3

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
#include "gk3/sidney/sidney_square.h"

namespace Gk3 {

SidneySquare::SidneySquare() : _center(0, 0), _width(0), _height(0), _rotation(0), _sizeLocked(0), _positionLocked(0) {
	_primitiveType = kTypeSquare;
}

SidneySquare::SidneySquare(int dynamicCtor) : SidneyPrimitive(dynamicCtor), _center(0, 0), _width(0), _height(0), _rotation(0), _sizeLocked(0), _positionLocked(0) {
}

SidneySquare::~SidneySquare() {
}

SidneySquare *SidneySquare::createInstance() {
	return new SidneySquare(0);
}

void SidneySquare::serializeFieldsCallback(SidneySquare *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneySquare::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	Persist::persistValue(persist, "centerX", &_center.x, &defaultZeroInt);
	Persist::persistValue(persist, "centerY", &_center.y, &defaultZeroInt);
	Persist::persistValue(persist, "width", &_width, &defaultZeroInt);
	Persist::persistValue(persist, "height", &_height, &defaultZeroInt);
	Persist::persistValue(persist, "rotationValue", &_rotation, &defaultZeroInt);
	Persist::persistValue(persist, "sizeLocked", &_sizeLocked, &defaultZeroInt);
	Persist::persistValue(persist, "posLocked", &_positionLocked, &defaultZeroInt);
}

bool SidneySquare::isPoint() {
	return false;
}

bool SidneySquare::isLine() {
	return false;
}

bool SidneySquare::isCircle() {
	return false;
}

bool SidneySquare::isSquare() {
	return true;
}

bool SidneySquare::isGrid() {
	return false;
}

bool SidneySquare::isHexagram() {
	return false;
}

Point *SidneySquare::getPosition(Point *result) {
	result->x = _center.x;
	result->y = _center.y;
	return result;
}

Point *SidneySquare::getSize(Point *result) {
	result->x = _width;
	result->y = _height;
	return result;
}

bool SidneySquare::containsPoint(const Point *point) {
	Vec2 polygon[4];
	Vec2 testPoint;

	testPoint.x = (float)point->x;
	testPoint.y = (float)point->y;
	getCorners(polygon);
	return Gk3Engine::pointInPolygon2D(&testPoint, polygon, 4);
}

void SidneySquare::getCorners(Vec2 *corners) {
	corners[0].x = (float)((double)_center.x - (double)_width * 0.5);
	corners[0].y = (float)((double)_center.y - (double)_height * 0.5);
	corners[1].x = (float)((double)_width * 0.5 + (double)_center.x);
	corners[1].y = (float)((double)_center.y - (double)_height * 0.5);
	corners[2].x = (float)((double)_width * 0.5 + (double)_center.x);
	corners[2].y = (float)((double)_height * 0.5 + (double)_center.y);
	corners[3].x = (float)((double)_center.x - (double)_width * 0.5);
	corners[3].y = (float)((double)_height * 0.5 + (double)_center.y);
	rotatePoints(corners, _center.x, _center.y, _rotation, 4);
}

void SidneySquare::draw(GSurface *surface, int collisionPass, int selected) {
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
		warning("SidneySquare::draw(): the scale is zero");
		return;
	}

	Vec2 corners[4];
	int32 x[4];
	int32 y[4];

	getCorners(corners);

	for (int32 i = 0; i < 4; i++) {
		x[i] = (int32)((double)corners[i].x / (double)_scale + (double)_origin.x);
		y[i] = (int32)((double)corners[i].y / (double)_scale + (double)_origin.y);
	}

	drawLine(surface, x[0], y[0], x[1], y[1], pixel, penWidth);
	drawLine(surface, x[1], y[1], x[2], y[2], pixel, penWidth);
	drawLine(surface, x[2], y[2], x[3], y[3], pixel, penWidth);
	drawLine(surface, x[3], y[3], x[0], y[0], pixel, penWidth);
}

void SidneySquare::setSquare(int32 centerX, int32 centerY, int32 width, int32 height) {
	_center.x = centerX;
	_center.y = centerY;
	_width = width;
	_height = height;
}

void SidneySquare::setPosition(int32 x, int32 y) {
	_center.x = x;
	_center.y = y;
}

void SidneySquare::setPosition(const Point *point) {
	_center.x = point->x;
	_center.y = point->y;
}

void SidneySquare::moveBy(int32 deltaX, int32 deltaY) {
	_center.x += deltaX;
	_center.y += deltaY;
}

void SidneySquare::setSize(int32 width, int32 height) {
	_width = width;
	_height = height;
}

void SidneySquare::setRotation(int rotation) {
	_rotation = rotation;
}

} // End of namespace Gk3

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

#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_point.h"

namespace Gk3 {

SidneyPoint::SidneyPoint() : _point(0, 0) {
	_primitiveType = kTypePoint;
}

SidneyPoint::SidneyPoint(int dynamicCtor) : SidneyPrimitive(dynamicCtor), _point(0, 0) {
}

SidneyPoint::~SidneyPoint() {
}

SidneyPoint *SidneyPoint::createInstance() {
	return new SidneyPoint(0);
}

void SidneyPoint::serializeFieldsCallback(SidneyPoint *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyPoint::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	Persist::persistValue(persist, "pointX", &_point.x, &defaultZeroInt);
	Persist::persistValue(persist, "pointY", &_point.y, &defaultZeroInt);
}

bool SidneyPoint::isPoint() {
	return true;
}

bool SidneyPoint::isLine() {
	return false;
}

bool SidneyPoint::isCircle() {
	return false;
}

bool SidneyPoint::isSquare() {
	return false;
}

bool SidneyPoint::isGrid() {
	return false;
}

bool SidneyPoint::isHexagram() {
	return false;
}

Point *SidneyPoint::getPosition(Point *result) {
	result->x = _point.x;
	result->y = _point.y;
	return result;
}

void SidneyPoint::setPoint(int32 x, int32 y) {
	_point.x = x;
	_point.y = y;
}

void SidneyPoint::setPosition(int32 x, int32 y) {
	_point.x = x;
	_point.y = y;
}

void SidneyPoint::setPosition(const Point *point) {
	_point.x = point->x;
	_point.y = point->y;
}

void SidneyPoint::moveBy(int32 deltaX, int32 deltaY) {
	_point.x += deltaX;
	_point.y += deltaY;
}

bool SidneyPoint::containsPoint(const Point *point) {
	return false;
}

void SidneyPoint::draw(GSurface *surface, int collisionPass, int selected) {
	int32 penWidth = 0;
	uint32 pixel;

	if (collisionPass) {
		pixel = _collisionColor;
	} else if (_locked) {
		pixel = colorRefToPixel(surface, 16711680);
		penWidth = 2;
	} else if (selected) {
		pixel = colorRefToPixel(surface, 1644825);
		penWidth = 3;
	} else {
		pixel = colorRefToPixel(surface, _color);
	}

	if (_scale == 0) {
		warning("SidneyPoint::draw(): the scale is zero");
		return;
	}

	int32 centerX = _point.x / _scale + _origin.x;
	int32 centerY = _origin.y + _point.y / _scale;

	drawEllipse(surface, centerX - 3, centerY - 3, centerX + 3, centerY + 3, pixel, penWidth, true);
}

} // End of namespace Gk3

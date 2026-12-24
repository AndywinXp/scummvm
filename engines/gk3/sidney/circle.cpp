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
#include "gk3/sidney/primitives.h"

namespace Gk3 {

SidneyCircle::SidneyCircle() : _center(0, 0), _radius(0) {
	ClassInfo::registerObject("SidneyCircle", this);
	_primitiveType = kTypeCircle;
}

SidneyCircle::SidneyCircle(int dynamicCtor) : SidneyPrimitive(dynamicCtor), _center(0, 0), _radius(0) {
	ClassInfo::registerObject("SidneyCircle", this);
}

SidneyCircle::~SidneyCircle() {
	ClassInfo::unregisterObject("SidneyCircle", this);
}

ClassInfo *SidneyCircle::initClassInfo() {
	static const char *const parents[] = {"SidneyPrimitive"};

	return new ClassInfo("SidneyCircle", 1, 64, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyCircle::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyCircle::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyCircle::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyCircle", kInstanceKindHeap);
}

void SidneyCircle::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyCircle *SidneyCircle::createInstance() {
	return new SidneyCircle(0);
}

void SidneyCircle::serializeFieldsCallback(SidneyCircle *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyCircle::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "circleX", &_center.x, &defaultZero);
	Persist::persistValue(persist, "circleY", &_center.y, &defaultZero);
	Persist::persistValue(persist, "radius", &_radius, &defaultZero);
}

bool SidneyCircle::isPoint() {
	return false;
}

bool SidneyCircle::isLine() {
	return false;
}

bool SidneyCircle::isCircle() {
	return true;
}

bool SidneyCircle::isSquare() {
	return false;
}

bool SidneyCircle::isGrid() {
	return false;
}

bool SidneyCircle::isHexagram() {
	return false;
}

Point *SidneyCircle::getPosition(Point *result) {
	result->x = _center.x;
	result->y = _center.y;
	return result;
}

void SidneyCircle::setCircle(int32 x, int32 y, int32 radius) {
	_center.x = x;
	_center.y = y;
	_radius = radius;
}

void SidneyCircle::setPosition(int32 x, int32 y) {
	_center.x = x;
	_center.y = y;
}

void SidneyCircle::setPosition(const Point *point) {
	_center.x = point->x;
	_center.y = point->y;
}

void SidneyCircle::moveBy(int32 deltaX, int32 deltaY) {
	_center.x += deltaX;
	_center.y += deltaY;
}

bool SidneyCircle::containsPoint(const Point *point) {
	return pointDistance(&_center, point) <= _radius;
}

void SidneyCircle::draw(GSurface *surface, int collisionPass, int selected) {
	int32 penWidth = 2;
	uint32 pixel;

	if (collisionPass) {
		pixel = _collisionColor;
		penWidth = 6;
	} else if (_locked) {
		pixel = colorRefToPixel(surface, 16711680);
	} else if (selected) {
		pixel = colorRefToPixel(surface, 1644825);
		penWidth = 3;
	} else {
		pixel = colorRefToPixel(surface, _color);
	}

	if (_scale == 0) {
		warning("SidneyCircle::draw(): the scale is zero");
		return;
	}

	int32 left = (_center.x + _origin.x - _radius) / _scale;
	int32 top = (_center.y + _origin.y - _radius) / _scale;
	int32 right = (_radius + _center.x + _origin.x) / _scale;
	int32 bottom = (_radius + _center.y + _origin.y) / _scale;

	drawEllipse(surface, left, top, right, bottom, pixel, penWidth, false);
}

} // End of namespace Gk3

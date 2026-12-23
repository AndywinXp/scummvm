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
#include "gk3/sidney/sidney_line.h"

namespace Gk3 {

SidneyLine::SidneyLine() : SidneyPrimitive(), _startX(0), _startY(0), _endX(0), _endY(0) {
	_primitiveType = kTypeLine;
}

SidneyLine::SidneyLine(int dynamicCtor) : SidneyPrimitive(dynamicCtor), _startX(0), _startY(0), _endX(0), _endY(0) {
}

SidneyLine::~SidneyLine() {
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

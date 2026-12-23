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
#include "gk3/sidney/sidney_grid.h"

namespace Gk3 {

SidneyGrid::SidneyGrid() : _gridType(0), _size(32), _divisions(2), _center(0, 0), _rotation(0) {
	_primitiveType = kTypeGrid;
}

SidneyGrid::SidneyGrid(int dynamicCtor) : SidneyPrimitive(dynamicCtor), _gridType(0), _size(0), _divisions(0), _center(0, 0), _rotation(0) {
}

SidneyGrid::~SidneyGrid() {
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

} // End of namespace Gk3

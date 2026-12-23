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
#include "gk3/graphics/g_surface.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_primitive.h"

namespace Gk3 {

SidneyPrimitive::SidneyPrimitive() : _scale(1), _color(65280), _collisionColor(0), _origin(0, 0), _locked(0), _primitiveType(0) {
}

SidneyPrimitive::SidneyPrimitive(int dynamicCtor) : _scale(0), _color(0), _collisionColor(0), _origin(0, 0), _locked(0), _primitiveType(0) {
}

SidneyPrimitive::~SidneyPrimitive() {
}

SidneyPrimitive *SidneyPrimitive::createInstance() {
	return new SidneyPrimitive(0);
}

void SidneyPrimitive::serializeFieldsCallback(SidneyPrimitive *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyPrimitive::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const uint32 defaultZeroUnsigned = 0;

	Persist::persistValue(persist, "scale", &_scale, &defaultZeroInt);
	Persist::persistValue(persist, "color", &_color, &defaultZeroUnsigned);
	Persist::persistValue(persist, "originX", &_origin.x, &defaultZeroInt);
	Persist::persistValue(persist, "originY", &_origin.y, &defaultZeroInt);
	Persist::persistValue(persist, "fLocked", &_locked, &defaultZeroInt);
	Persist::persistString(persist, "primitiveName", &_primitiveName);
	Persist::persistValue(persist, "primitiveType", &_primitiveType, &defaultZeroInt);
}

bool SidneyPrimitive::isPoint() {
	return false;
}

bool SidneyPrimitive::isLine() {
	return false;
}

bool SidneyPrimitive::isCircle() {
	return false;
}

bool SidneyPrimitive::isSquare() {
	return false;
}

bool SidneyPrimitive::isGrid() {
	return false;
}

bool SidneyPrimitive::isHexagram() {
	return false;
}

Point *SidneyPrimitive::getPosition(Point *result) {
	result->x = -1;
	result->y = -1;
	return result;
}

bool SidneyPrimitive::containsPoint(const Point *point) {
	return false;
}

void SidneyPrimitive::setPosition(int32 x, int32 y) {
	_origin.x = x;
	_origin.y = y;
}

void SidneyPrimitive::setPosition(const Point *point) {
	_origin.x = point->x;
	_origin.y = point->y;
}

void SidneyPrimitive::moveBy(int32 deltaX, int32 deltaY) {
	_origin.x += deltaX;
	_origin.y += deltaY;
}

void SidneyPrimitive::setOrigin(const Point *point) {
	_origin.x = point->x;
	_origin.y = point->y;
}

void SidneyPrimitive::setOrigin(int32 x, int32 y) {
	_origin.x = x;
	_origin.y = y;
}

void SidneyPrimitive::setScale(int scale) {
	_scale = scale;
}

void SidneyPrimitive::draw(GSurface *surface, int collisionPass, int selected) {
}

uint32 SidneyPrimitive::colorRefToPixel(GSurface *surface, uint32 colorRef) {
	return surface->packColor(colorRef);
}

void SidneyPrimitive::plotDisc(uint16 *bits, int32 pitch, int32 width, int32 height, int32 centerX, int32 centerY, int32 diameter, uint16 pixel) {
	if (diameter <= 1) {
		if (centerX >= 0 && centerY >= 0 && centerX < width && centerY < height)
			bits[centerX + centerY * pitch] = pixel;

		return;
	}

	double offset = (diameter & 1) ? 0.5 : 1.0;
	double radius = diameter / 2.0;
	int32 reach = diameter / 2 + 1;

	for (int32 y = centerY - reach; y <= centerY + reach; y++) {
		for (int32 x = centerX - reach; x <= centerX + reach; x++) {
			double distanceX = (x + 0.5) - (centerX + offset);
			double distanceY = (y + 0.5) - (centerY + offset);

			if (distanceX * distanceX + distanceY * distanceY > radius * radius)
				continue;

			if (x >= 0 && y >= 0 && x < width && y < height)
				bits[x + y * pitch] = pixel;
		}
	}
}

void SidneyPrimitive::drawLine(GSurface *surface, int32 startX, int32 startY, int32 endX, int32 endY, uint32 pixel, int32 penWidth) {
	uint16 *bits = (uint16 *)surface->lock(1);

	if (!bits) {
		warning("SidneyPrimitive::drawLine(): the surface has no pixels");
		return;
	}

	int32 pitch = surface->getPitch() >> 1;
	int32 width = surface->getWidth();
	int32 height = surface->getHeight();
	int32 deltaX = endX > startX ? endX - startX : startX - endX;
	int32 deltaY = endY > startY ? endY - startY : startY - endY;
	int32 stepX = startX < endX ? 1 : -1;
	int32 stepY = startY < endY ? 1 : -1;
	int32 error = deltaX - deltaY;
	int32 x = startX;
	int32 y = startY;

	while (x != endX || y != endY) {
		plotDisc(bits, pitch, width, height, x, y, penWidth, (uint16)pixel);

		int32 doubled = 2 * error;

		if (doubled > -deltaY) {
			error -= deltaY;
			x += stepX;
		}

		if (doubled < deltaX) {
			error += deltaX;
			y += stepY;
		}
	}

	surface->unlock();
}

void SidneyPrimitive::drawEllipse(GSurface *surface, int32 left, int32 top, int32 right, int32 bottom, uint32 pixel, int32 penWidth, bool filled) {
	int32 boxWidth = right - left;
	int32 boxHeight = bottom - top;

	if (boxWidth <= 0 || boxHeight <= 0)
		return;

	uint16 *bits = (uint16 *)surface->lock(1);

	if (!bits) {
		warning("SidneyPrimitive::drawEllipse(): the surface has no pixels");
		return;
	}

	int32 pitch = surface->getPitch() >> 1;
	int32 width = surface->getWidth();
	int32 height = surface->getHeight();
	double pen = penWidth > 1 ? penWidth : 1;
	double centerX = left + boxWidth / 2.0;
	double centerY = top + boxHeight / 2.0;
	double radiusX = boxWidth / 2.0;
	double radiusY = boxHeight / 2.0;
	double radius = (radiusX + radiusY) / 2.0;
	int32 reach = (int32)(pen / 2.0) + 1;

	for (int32 y = top - reach; y < bottom + reach; y++) {
		for (int32 x = left - reach; x < right + reach; x++) {
			if (x < 0 || y < 0 || x >= width || y >= height)
				continue;

			double normalizedX = (x + 0.5 - centerX) / radiusX;
			double normalizedY = (y + 0.5 - centerY) / radiusY;
			double distance = (sqrt(normalizedX * normalizedX + normalizedY * normalizedY) - 1.0) * radius;

			if (filled) {
				if (distance > pen / 2.0)
					continue;
			} else {
				if (distance > pen / 2.0 || distance < -pen / 2.0)
					continue;
			}

			bits[x + y * pitch] = (uint16)pixel;
		}
	}

	surface->unlock();
}

void SidneyPrimitive::rotatePoints(Vec2 *points, int32 centerX, int32 centerY, int32 degrees, int32 count) {
	if (count <= 0)
		return;

	double angle = (double)degrees * 3.1415927f * 0.0055555557f;
	float centerXFloat = (float)centerX;
	float centerYFloat = (float)centerY;

	for (int32 i = 0; i < count; i++) {
		float offsetX = points[i].x - centerXFloat;
		float offsetY = points[i].y - centerYFloat;
		float rotatedX = (float)(cos(angle) * offsetX);

		rotatedX = (float)(rotatedX - sin(angle) * offsetY);

		float scaledY = (float)(cos(angle) * offsetY);

		points[i].y = (float)(sin(angle) * offsetX + scaledY);
		points[i].x = rotatedX;
		points[i].x = centerXFloat + points[i].x;
		points[i].y = centerYFloat + points[i].y;
	}
}

Common::String SidneyPrimitive::formatLonLat(const Point *point, const char *format) {
	float longitude = (float)((double)point->x * 0.00010599415f + 2.241667f);
	float latitude = (float)((double)point->y * -0.000057261699f + 42.954166f);
	int32 longitudeDegrees = (int32)(int64)longitude;
	double longitudeMinutes = (longitude - (double)longitudeDegrees) * 60.0f;
	double longitudeSeconds = (longitudeMinutes - (double)(int32)(int64)longitudeMinutes) * 60.0f;
	int32 latitudeDegrees = (int32)(int64)latitude;
	double latitudeMinutes = (latitude - (double)latitudeDegrees) * 60.0f;
	double latitudeSeconds = (latitudeMinutes - (double)(int32)(int64)latitudeMinutes) * 60.0f;
	return Common::String::format(format, longitudeDegrees, (uint32)(int64)longitudeMinutes, (uint32)(int64)longitudeSeconds, (uint32)(int64)latitude, (uint32)(int64)latitudeMinutes, (uint32)(int64)latitudeSeconds);
}

int32 SidneyPrimitive::pointDistance(const Point *first, const Point *second) {
	int32 deltaY = second->y - first->y;
	int32 deltaX = second->x - first->x;
	return (int32)(int64)sqrt((double)(deltaY * deltaY + deltaX * deltaX));
}

int *SidneyPrimitive::wrapAngle360(int *angle) {
	while (*angle >= 360)
		*angle -= 360;

	while (*angle < 0)
		*angle += 360;

	return angle;
}

int32 SidneyPrimitive::angleBetweenDirections(const Point *first, const Point *second) {
	Vec2 firstDirection;
	Vec2 secondDirection;

	firstDirection.x = (float)first->x;
	firstDirection.y = (float)first->y;
	secondDirection.x = (float)second->x;
	secondDirection.y = (float)second->y;
	firstDirection.normalize();
	secondDirection.normalize();

	float firstHeading = firstDirection.getHeading();
	return (int32)(int64)((double)(firstHeading - secondDirection.getHeading()) * 0.15915494f * 360.0f);
}

bool SidneyPrimitive::isPointStrictlyInsideRect(const Point *point, const Rect *rect) {
	if (point->x > rect->left && point->x < rect->right)
		return point->y > rect->top && point->y < rect->bottom;

	return false;
}

} // End of namespace Gk3

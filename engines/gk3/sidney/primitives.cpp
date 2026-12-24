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
#include "gk3/config/config.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage.h"
#include "gk3/game/std_deque.h"
#include "gk3/graphics/auto_resources.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/sprite.h"
#include "gk3/graphics/surface_processors.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layers.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/primitives.h"
#include "gk3/sidney/screens.h"
#include "gk3/sidney/sidney_mgr.h"

namespace Gk3 {

static const int32 kLargeTheOffsetX = -8;
static const int32 kLargeTheOffsetY = -39;
static const int32 kLargeSiteOffsetX = -35;
static const int32 kLargeSiteOffsetY = 15;
static const int32 kSmallTheOffsetX = -5;
static const int32 kSmallTheOffsetY = -14;
static const int32 kSmallSiteOffsetX = -12;
static const int32 kSmallSiteOffsetY = 4;

SidneyPrimitive::SidneyPrimitive() : _scale(1), _color(65280), _collisionColor(0), _origin(0, 0), _locked(0), _primitiveType(0) {
	ClassInfo::registerObject("SidneyPrimitive", this);
}

SidneyPrimitive::SidneyPrimitive(int dynamicCtor) : _scale(0), _color(0), _collisionColor(0), _origin(0, 0), _locked(0), _primitiveType(0) {
	ClassInfo::registerObject("SidneyPrimitive", this);
}

SidneyPrimitive::~SidneyPrimitive() {
	ClassInfo::unregisterObject("SidneyPrimitive", this);
}

ClassInfo *SidneyPrimitive::initClassInfo() {
	return new ClassInfo("SidneyPrimitive", 3, 48, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyPrimitive::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyPrimitive::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *SidneyPrimitive::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyPrimitive", kInstanceKindHeap);
}

void SidneyPrimitive::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

SidneyPoint::SidneyPoint() : _point(0, 0) {
	ClassInfo::registerObject("SidneyPoint", this);
	_primitiveType = kTypePoint;
}

SidneyPoint::SidneyPoint(int dynamicCtor) : SidneyPrimitive(dynamicCtor), _point(0, 0) {
	ClassInfo::registerObject("SidneyPoint", this);
}

SidneyPoint::~SidneyPoint() {
	ClassInfo::unregisterObject("SidneyPoint", this);
}

ClassInfo *SidneyPoint::initClassInfo() {
	static const char *const parents[] = {"SidneyPrimitive"};

	return new ClassInfo("SidneyPoint", 1, 60, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyPoint::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyPoint::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyPoint::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyPoint", kInstanceKindHeap);
}

void SidneyPoint::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

SidneySquare::SidneySquare() : _center(0, 0), _width(0), _height(0), _rotation(0), _sizeLocked(0), _positionLocked(0) {
	ClassInfo::registerObject("SidneySquare", this);
	_primitiveType = kTypeSquare;
}

SidneySquare::SidneySquare(int dynamicCtor) : SidneyPrimitive(dynamicCtor), _center(0, 0), _width(0), _height(0), _rotation(0), _sizeLocked(0), _positionLocked(0) {
	ClassInfo::registerObject("SidneySquare", this);
}

SidneySquare::~SidneySquare() {
	ClassInfo::unregisterObject("SidneySquare", this);
}

ClassInfo *SidneySquare::initClassInfo() {
	static const char *const parents[] = {"SidneyPrimitive"};

	return new ClassInfo("SidneySquare", 1, 80, 500, reinterpret_cast<CreateInstanceFunction>(&SidneySquare::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneySquare::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneySquare::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneySquare", kInstanceKindHeap);
}

void SidneySquare::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

SidneySerpent::SidneySerpent() : _position(0, 0), _largeSerpent(0), _smallSerpent(0) {
	ClassInfo::registerObject("SidneySerpent", this);
	_primitiveType = kTypeSerpent;
	_largeSerpent = g_engine->getSprite("serpent", 0, 0);
	_smallSerpent = g_engine->getSprite("serplitmap", 0, 0);
}

SidneySerpent::SidneySerpent(int dynamicCtor) : SidneyPrimitive(dynamicCtor), _position(0, 0), _largeSerpent(0), _smallSerpent(0) {
	ClassInfo::registerObject("SidneySerpent", this);
}

SidneySerpent::~SidneySerpent() {
	ClassInfo::unregisterObject("SidneySerpent", this);
}

ClassInfo *SidneySerpent::initClassInfo() {
	static const char *const parents[] = {"SidneyPrimitive"};

	return new ClassInfo("SidneySerpent", 2, 68, 500, reinterpret_cast<CreateInstanceFunction>(&SidneySerpent::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneySerpent::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneySerpent::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneySerpent", kInstanceKindHeap);
}

void SidneySerpent::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneySerpent *SidneySerpent::createInstance() {
	return new SidneySerpent(0);
}

void SidneySerpent::serializeFieldsCallback(SidneySerpent *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneySerpent::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;

	Persist::persistPointWithDefault(persist, "mPos", &_position.x);
	persist->persistSpriteHandle("mLargeSerpent", &_largeSerpent, &defaultSpriteHandle);
	persist->persistSpriteHandle("mSmallSerpent", &_smallSerpent, &defaultSpriteHandle);
}

bool SidneySerpent::isPoint() {
	return false;
}

bool SidneySerpent::isLine() {
	return false;
}

bool SidneySerpent::isCircle() {
	return false;
}

bool SidneySerpent::isSquare() {
	return false;
}

bool SidneySerpent::isGrid() {
	return false;
}

bool SidneySerpent::isHexagram() {
	return false;
}

bool SidneySerpent::containsPoint(const Point *point) {
	return false;
}

void SidneySerpent::draw(GSurface *surface, int collisionPass, int selected) {
}

Point *SidneySerpent::getSize(Point *result) {
	result->x = _position.x;
	result->y = _position.y;
	return result;
}

void SidneySerpent::drawSprite(const GAutoSprite *destination) {
	if (_scale == 1) {
		Point position(_origin.x + _position.x, _origin.y + _position.y);

		g_engine->blitSprite(destination->getHandle(), _largeSerpent, &position, nullptr, nullptr);
	} else if (_scale == 4) {
		Point position(_position.x / 4, _position.y / 4);

		g_engine->blitSprite(destination->getHandle(), _smallSerpent, &position, nullptr, nullptr);
	}
}

void SidneySerpent::setPosition(int32 x, int32 y) {
	_position.x = x;
	_position.y = y;
}

void SidneySerpent::setPosition(const Point *point) {
	_position = *point;
}

void SidneySerpent::moveBy(int32 deltaX, int32 deltaY) {
	_position.x += deltaX;
	_position.y += deltaY;
}

SidneyTheSite::SidneyTheSite() : _position(0, 0), _largeThe(0), _largeSite(0), _smallThe(0), _smallSite(0) {
	ClassInfo::registerObject("SidneyTheSite", this);
	_primitiveType = kTypeTheSite;
	_largeThe = g_engine->getSprite("maplg_the", 0, 0);
	_largeSite = g_engine->getSprite("maplg_site", 0, 0);
	_smallThe = g_engine->getSprite("mapsm_the", 0, 0);
	_smallSite = g_engine->getSprite("mapsm_site", 0, 0);
}

SidneyTheSite::SidneyTheSite(int dynamicCtor) : SidneyPrimitive(dynamicCtor), _position(0, 0), _largeThe(0), _largeSite(0), _smallThe(0), _smallSite(0) {
	ClassInfo::registerObject("SidneyTheSite", this);
}

SidneyTheSite::~SidneyTheSite() {
	ClassInfo::unregisterObject("SidneyTheSite", this);
}

ClassInfo *SidneyTheSite::initClassInfo() {
	static const char *const parents[] = {"SidneyPrimitive"};

	return new ClassInfo("SidneyTheSite", 1, 76, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyTheSite::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyTheSite::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyTheSite::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyTheSite", kInstanceKindHeap);
}

void SidneyTheSite::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyTheSite *SidneyTheSite::createInstance() {
	return new SidneyTheSite(0);
}

void SidneyTheSite::serializeFieldsCallback(SidneyTheSite *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyTheSite::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;

	Persist::persistPointWithDefault(persist, "mPos", &_position.x);
	persist->persistSpriteHandle("mLargeThe", &_largeThe, &defaultSpriteHandle);
	persist->persistSpriteHandle("mLargeSite", &_largeSite, &defaultSpriteHandle);
	persist->persistSpriteHandle("mSmallThe", &_smallThe, &defaultSpriteHandle);
	persist->persistSpriteHandle("mSmallSite", &_smallSite, &defaultSpriteHandle);
}

bool SidneyTheSite::isPoint() {
	return false;
}

bool SidneyTheSite::isLine() {
	return false;
}

bool SidneyTheSite::isCircle() {
	return false;
}

bool SidneyTheSite::isGrid() {
	return false;
}

bool SidneyTheSite::isSquare() {
	return false;
}

bool SidneyTheSite::isHexagram() {
	return false;
}

bool SidneyTheSite::containsPoint(const Point *point) {
	return false;
}

void SidneyTheSite::draw(GSurface *surface, int collisionPass, int selected) {
}

Point *SidneyTheSite::getSize(Point *result) {
	*result = _position;
	return result;
}

void SidneyTheSite::drawSprites(const GAutoSprite *destination) {
	if (_scale == 1) {
		Point position(kLargeTheOffsetX + _origin.x + _position.x, _origin.y + _position.y + kLargeTheOffsetY);

		g_engine->blitSprite(destination->getHandle(), _largeThe, &position, nullptr, nullptr);

		position = Point(kLargeSiteOffsetX + _origin.x + _position.x, _origin.y + _position.y + kLargeSiteOffsetY);

		g_engine->blitSprite(destination->getHandle(), _largeSite, &position, nullptr, nullptr);
	} else if (_scale == 4) {
		Point position(kSmallTheOffsetX + _position.x / 4, kSmallTheOffsetY + _position.y / 4);

		g_engine->blitSprite(destination->getHandle(), _smallThe, &position, nullptr, nullptr);

		position = Point(kSmallSiteOffsetX + _position.x / _scale, kSmallSiteOffsetY + _position.y / _scale);

		g_engine->blitSprite(destination->getHandle(), _smallSite, &position, nullptr, nullptr);
	}
}

void SidneyTheSite::setPosition(int32 x, int32 y) {
	_position.x = x;
	_position.y = y;
}

void SidneyTheSite::setPosition(const Point *point) {
	_position = *point;
}

void SidneyTheSite::moveBy(int32 deltaX, int32 deltaY) {
	_position.x += deltaX;
	_position.y += deltaY;
}

SidneyScrollMap::SidneyScrollMap() : _mainMap(nullptr), _mapScreen(nullptr), _sidneyMgr(nullptr), _scrollX(0), _scrollY(64), _width(271), _height(324) {
	ClassInfo::registerObject("SidneyScrollMap", this);
	createSprites();
	_sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
}

SidneyScrollMap::SidneyScrollMap(int dynamicCtor) : SpriteControl(dynamicCtor), GNotifyTarget(dynamicCtor), _mainMap(nullptr), _mapScreen(nullptr), _sidneyMgr(nullptr), _scrollX(0), _scrollY(0), _width(0), _height(0) {
	ClassInfo::registerObject("SidneyScrollMap", this);
}

SidneyScrollMap::~SidneyScrollMap() {
	ClassInfo::unregisterObject("SidneyScrollMap", this);
	_collisionSprite.release();
	_scrollSprite.release();
}

ClassInfo *SidneyScrollMap::initClassInfo() {
	static const char *const parents[] = {"SpriteControl", "GNotifyTarget"};

	return new ClassInfo("SidneyScrollMap", 2, 120, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyScrollMap::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyScrollMap::serializeFieldsCallback), nullptr, 2, parents);
}

void *SidneyScrollMap::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyScrollMap", kInstanceKindHeap);
}

void SidneyScrollMap::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyScrollMap *SidneyScrollMap::createInstance() {
	return new SidneyScrollMap(0);
}

void SidneyScrollMap::serializeFieldsCallback(SidneyScrollMap *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyScrollMap::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	persist->persistInstanceReference("pMainMap", (void **)&_mainMap, ClassInfo::findByName("SidneyMainMap"));
	persist->persistInstanceReference("pMapScreen", (void **)&_mapScreen, ClassInfo::findByName("SidneyMapScreen"));
	persist->persistInstanceReference("mSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	Persist::persistValue(persist, "scrollX", &_scrollX, &defaultZeroInt);
	Persist::persistValue(persist, "scrollY", &_scrollY, &defaultZeroInt);
	Persist::persistValue(persist, "width", &_width, &defaultZeroInt);
	Persist::persistValue(persist, "height", &_height, &defaultZeroInt);

	if (!persist->isSaving())
		createSprites();
}

void SidneyScrollMap::createSprites() {
	_scrollSprite.create("sidney_scrollmap", 271, 324, 0);
	g_engine->getSpriteObject(_scrollSprite.getHandle())->getSurface()->setTransparent(1);
	g_engine->getSpriteObject(_scrollSprite.getHandle())->getSurface()->setColorKey(0);
	g_engine->getSpriteObject(_scrollSprite.getHandle())->setVisible(false);
	_collisionSprite.create("sidney_collisionmap", 271, 324, 0);
	g_engine->getSpriteObject(_collisionSprite.getHandle())->getSurface()->setTransparent(1);
	g_engine->getSpriteObject(_collisionSprite.getHandle())->getSurface()->setColorKey(0);
	g_engine->getSpriteObject(_collisionSprite.getHandle())->setVisible(false);
}

void SidneyScrollMap::releaseResources() {
	if (_scrollSprite.getHandle()) {
		_scrollSprite.assign(0);
		_collisionSprite.assign(0);
	}

	if (_sprite)
		g_engine->unloadSpriteIfUnused(_sprite);
}

void SidneyScrollMap::setMainMap(SidneyMainMap *mainMap) {
	_mainMap = mainMap;
}

void SidneyScrollMap::setMapScreen(SidneyMapScreen *mapScreen) {
	_mapScreen = mapScreen;
}

void SidneyScrollMap::scrollTo(int32 x, int32 y) {
	_scrollX = x;
	_scrollY = y;

	if (x < 0)
		_scrollX = 0;

	if (y < 0)
		_scrollY = 0;

	if (_scrollX > 1368 - _width)
		_scrollX = 1368 - _width;

	if (_scrollY > 1368 - _height)
		_scrollY = 1368 - _height;

	invalidate();

	if (!_mainMap) {
		warning("SidneyScrollMap::scrollTo(): there is no main map");
		return;
	}

	_mainMap->invalidate();
}

void SidneyScrollMap::onNotifyTarget(int code) {
}

int SidneyScrollMap::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	return 0;
}

int SidneyScrollMap::onLeftUp(const Point *point) {
	int32 top = _rect.top;
	int32 left = _rect.left;
	Notify notify;

	notify.setTarget(0);
	notify.setCode(0);

	if (point->x <= left || point->x >= left + _width)
		return 0;

	if (point->y <= top || point->y >= top + _height)
		return 0;

	if (!_mapScreen || !_mainMap || !_sidneyMgr) {
		warning("SidneyScrollMap::onLeftUp(): the map links are not set");
		return 0;
	}

	if (_mapScreen->getMapState() != 4)
		return 0;

	StageMgr *stageMgr = g_engine->getApp()->getStageMgr();
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

	if (stageMgr->getCurrentTime() == 12 && flagMgr->isFlagSet(114)) {
		_sidneyMgr->queueMsg("2G1SV621N1", nullptr, 1, true, true);
		_mapScreen->setMapState(0);
		_mapScreen->removeUnlockedPoints();
		_mainMap->setSelectedPrimitive(nullptr);
		return 1;
	}

	if (stageMgr->getCurrentTime() == 14 && flagMgr->getGlobalIntVar(8) > 11) {
		_sidneyMgr->queueMsg("1072W0LAX1", nullptr, 1, true, true);
		_mapScreen->setMapState(0);
		_mapScreen->removeUnlockedPoints();
		_mainMap->setSelectedPrimitive(nullptr);
		return 1;
	}

	SidneyPoint *primitive = new SidneyPoint();

	primitive->setPoint(point->x + _scrollX - left, point->y + _scrollY - top);
	primitive->setColor(65280);

	Point worldPoint(point->x + _scrollX - left, point->y + _scrollY - top);
	Common::String coordinates = SidneyPrimitive::formatLonLat(&worldPoint, _sidneyMgr->getSidneyText()->getString("MapLatLongText", "").c_str());
	Common::String note = Common::String::format(_sidneyMgr->getSidneyText()->getString("MapEnterPointNote", "").c_str(), coordinates.c_str());

	_mapScreen->setStatusText(note, false);
	_mainMap->addPrimitive(primitive);

	if (flagMgr->isFlagSet(115) && !flagMgr->isFlagSet(116)) {
		Point lockedPoint(812, 332);
		SidneyPrimitive *found = _mainMap->findPointNear(7, false, &lockedPoint);

		if (found) {
			notify.setTarget(static_cast<GNotifyTarget *>(_mapScreen)->getHandle());
			notify.setCode(52);
			_sidneyMgr->queueMsg("02O8O2ZRA1", &notify, 2, true, true);
			found->setLocked(1);

			Point position(812, 332);

			found->setPosition(&position);
			g_engine->getApp()->getGenerics()->setInvItemStatus("Grace_Coordinate_Paper_1", "NotPlaced");
			g_engine->getApp()->getGenerics()->setInvItemStatus("Grace_Coordinate_Paper_2", "NotPlaced");
			g_engine->getApp()->getGenerics()->setInvItemStatus("Grace_Coordinate_Paper_3", "GraceHas");
			SidneyMgr::setZodiacFlag(101);
			flagMgr->setFlag(116, true);
			g_engine->getApp()->getScoreMgr()->increaseScore(313);
		}
	}

	return 1;
}

void SidneyScrollMap::draw(int surface, const RectList *clip) {
	if (!_mainMap) {
		warning("SidneyScrollMap::draw(): there is no main map");
		return;
	}

	StdDeque<SidneyPrimitive *> primitives = _mainMap->getPrimitives();

	if (!_visible)
		return;

	if (!_scrollSprite.getHandle())
		createSprites();

	Point destination(_rect.left, _rect.top);
	Rect source(_scrollX, _scrollY, _scrollX + _width, _scrollY + _height);

	g_engine->blitSpriteClipped(surface, getSpriteHandle(), &destination, &source, clip, nullptr);
	g_engine->fillSpriteRectFactor(_scrollSprite.getHandle(), 0, nullptr, 1.0f);

	for (uint32 i = 0; i < primitives.size(); i++) {
		if (primitives[i]->getPrimitiveType() == SidneyPrimitive::kTypeSerpent) {
			primitives[i]->setOrigin(-_scrollX, -_scrollY);
			primitives[i]->setScale(1);
			static_cast<SidneySerpent *>(primitives[i])->drawSprite(&_scrollSprite);
		}

		if (primitives[i]->getPrimitiveType() == SidneyPrimitive::kTypeTheSite) {
			primitives[i]->setOrigin(-_scrollX, -_scrollY);
			primitives[i]->setScale(1);
			static_cast<SidneyTheSite *>(primitives[i])->drawSprites(&_scrollSprite);
		}
	}

	GSurface *scrollSurface = g_engine->getSpriteObject(_scrollSprite.getHandle())->getSurface();
	int type = 0;

	do {
		if (type == 5 || type == 6)
			type++;

		for (uint32 i = 0; i < primitives.size(); i++) {
			if (type == primitives[i]->getPrimitiveType()) {
				primitives[i]->setOrigin(-_scrollX, -_scrollY);
				primitives[i]->setScale(1);
				primitives[i]->draw(scrollSurface, 0, 0);
			}
		}

		type++;
	} while (type < 8);

	Point position(g_engine->getSidneyOrigin()->x + 9, g_engine->getSidneyOrigin()->y + 84);
	BlitFx fx;

	fx.function = 1;
	fx.srcOpacity = 0.6f;
	fx.dstOpacity = 0.4f;
	fx.alphaChannel = 0;
	fx.padding = 0;
	g_engine->blitSpriteClipped(g_engine->getPrimarySprite(), _scrollSprite.getHandle(), &position, nullptr, clip, &fx);
	clearCollisionSprite();

	GSurface *collisionSurface = g_engine->getSpriteObject(_collisionSprite.getHandle())->getSurface();

	for (uint32 i = 0; i < primitives.size(); i++) {
		primitives[i]->setOrigin(-_scrollX, -_scrollY);
		primitives[i]->setScale(1);
		primitives[i]->draw(collisionSurface, 1, 0);
	}
}

void SidneyScrollMap::clearCollisionSprite() {
	g_engine->fillSpriteRectFactor(_collisionSprite.getHandle(), 0, nullptr, 1.0f);
}

} // End of namespace Gk3

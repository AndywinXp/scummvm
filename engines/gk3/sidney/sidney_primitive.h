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

#ifndef GK3_SIDNEY_SIDNEY_PRIMITIVE_H
#define GK3_SIDNEY_SIDNEY_PRIMITIVE_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/point.h"
#include "gk3/base/rect.h"
#include "gk3/base/vec2.h"

namespace Gk3 {

class ClassInfo;
class GSurface;
class Persist;

class SidneyPrimitive {
public:
	enum PrimitiveType {
		kTypeGrid = 0,
		kTypeSquare = 1,
		kTypeCircle = 2,
		kTypeHexagram = 3,
		kTypeLine = 4,
		kTypeSerpent = 5,
		kTypeTheSite = 6,
		kTypePoint = 7
	};

	SidneyPrimitive();
	explicit SidneyPrimitive(int dynamicCtor);
	virtual ~SidneyPrimitive();

	virtual bool isPoint();
	virtual bool isLine();
	virtual bool isCircle();
	virtual bool isSquare();
	virtual bool isGrid();
	virtual bool isHexagram();
	virtual bool containsPoint(const Point *point);
	virtual void setPosition(const Point *point);
	virtual void setPosition(int32 x, int32 y);
	virtual void moveBy(int32 deltaX, int32 deltaY);
	virtual void draw(GSurface *surface, int collisionPass, int selected);
	virtual Point *getPosition(Point *result);

	void setOrigin(const Point *point);
	void setOrigin(int32 x, int32 y);
	void setScale(int scale);

	int getPrimitiveType() const { return _primitiveType; }
	int getScale() const { return _scale; }
	const Point *getOrigin() const { return &_origin; }
	uint32 getColor() const { return _color; }
	void setColor(uint32 color) { _color = color; }
	uint32 getCollisionColor() const { return _collisionColor; }
	void setCollisionColor(uint32 color) { _collisionColor = color; }
	int isLocked() const { return _locked; }
	void setLocked(int locked) { _locked = locked; }
	const Common::String &getPrimitiveName() const { return _primitiveName; }
	void setPrimitiveName(const char *name) { _primitiveName = name; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyPrimitive *object, Persist *persist, int version);
	static SidneyPrimitive *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

	// Replacement of the GDI pens, MoveToEx/LineTo and Ellipse calls of the original on a 16 bit surface
	static uint32 colorRefToPixel(GSurface *surface, uint32 colorRef);
	static void drawLine(GSurface *surface, int32 startX, int32 startY, int32 endX, int32 endY, uint32 pixel, int32 penWidth);
	static void drawEllipse(GSurface *surface, int32 left, int32 top, int32 right, int32 bottom, uint32 pixel, int32 penWidth, bool filled);
	static void rotatePoints(Vec2 *points, int32 centerX, int32 centerY, int32 degrees, int32 count);

	// Map math helpers of the original free functions (shared by the map classes)
	static Common::String formatLonLat(const Point *point, const char *format);
	static int32 pointDistance(const Point *first, const Point *second);
	static int *wrapAngle360(int *angle);
	static int32 angleBetweenDirections(const Point *first, const Point *second);
	static bool isPointStrictlyInsideRect(const Point *point, const Rect *rect);

protected:
	int _scale;
	uint32 _color;
	uint32 _collisionColor;
	Point _origin;
	int _locked;
	Common::String _primitiveName;
	int _primitiveType;

private:
	static void plotDisc(uint16 *bits, int32 pitch, int32 width, int32 height, int32 centerX, int32 centerY, int32 diameter, uint16 pixel);
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_PRIMITIVE_H

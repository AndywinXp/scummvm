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

#ifndef GK3_SIDNEY_PRIMITIVES_H
#define GK3_SIDNEY_PRIMITIVES_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"

namespace Gk3 {

class ClassInfo;
class GAutoSprite;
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
	static void operator delete(void *block);

	static uint32 colorRefToPixel(GSurface *surface, uint32 colorRef);
	static void drawLine(GSurface *surface, int32 startX, int32 startY, int32 endX, int32 endY, uint32 pixel, int32 penWidth);
	static void drawEllipse(GSurface *surface, int32 left, int32 top, int32 right, int32 bottom, uint32 pixel, int32 penWidth, bool filled);
	static void rotatePoints(Vec2 *points, int32 centerX, int32 centerY, int32 degrees, int32 count);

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

class SidneyCircle : public SidneyPrimitive {
public:
	SidneyCircle();
	explicit SidneyCircle(int dynamicCtor);
	~SidneyCircle() override;

	bool isPoint() override;
	bool isLine() override;
	bool isCircle() override;
	bool isSquare() override;
	bool isGrid() override;
	bool isHexagram() override;
	bool containsPoint(const Point *point) override;
	void setPosition(const Point *point) override;
	void setPosition(int32 x, int32 y) override;
	void moveBy(int32 deltaX, int32 deltaY) override;
	void draw(GSurface *surface, int collisionPass, int selected) override;
	Point *getPosition(Point *result) override;

	void setCircle(int32 x, int32 y, int32 radius);

	int32 getRadius() const { return _radius; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyCircle *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static SidneyCircle *createInstance();
	static ClassInfo *initClassInfo();

private:
	Point _center;
	int32 _radius;
};

class SidneyGrid : public SidneyPrimitive {
public:
	SidneyGrid();
	explicit SidneyGrid(int dynamicCtor);
	~SidneyGrid() override;

	bool isPoint() override;
	bool isLine() override;
	bool isCircle() override;
	bool isSquare() override;
	bool isGrid() override;
	bool isHexagram() override;
	bool containsPoint(const Point *point) override;
	void draw(GSurface *surface, int collisionPass, int selected) override;

	void setGrid(int32 centerX, int32 centerY, int32 size, int32 divisions, int gridType);
	void setRotation(int rotation);

	int32 getSize() const { return _size; }
	void setSize(int32 size) { _size = size; }
	int32 getDivisions() const { return _divisions; }
	void setDivisions(int32 divisions) { _divisions = divisions; }
	const Point &getCenter() const { return _center; }
	void setCenter(int32 x, int32 y) {
		_center.x = x;
		_center.y = y;
	}
	int getRotation() const { return _rotation; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyGrid *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static SidneyGrid *createInstance();
	static ClassInfo *initClassInfo();

private:
	int _gridType;
	int32 _size;
	int32 _divisions;
	Point _center;
	int _rotation;
};

class SidneyHexagram : public SidneyPrimitive {
public:
	SidneyHexagram();
	explicit SidneyHexagram(int dynamicCtor);
	~SidneyHexagram() override;

	bool isPoint() override;
	bool isLine() override;
	bool isCircle() override;
	bool isGrid() override;
	bool isSquare() override;
	bool isHexagram() override;
	Point *getPosition(Point *result) override;
	bool containsPoint(const Point *point) override;
	void draw(GSurface *surface, int collisionPass, int selected) override;
	void setPosition(const Point *point) override;
	void setPosition(int32 x, int32 y) override;
	void moveBy(int32 deltaX, int32 deltaY) override;

	void setHexagram(int32 centerX, int32 centerY, int32 size);
	void setRotation(int32 rotation);

	int32 getSize() const { return _size; }
	void setSize(int32 size) { _size = size; }
	int32 getRotation() const { return _rotationValue; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyHexagram *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static SidneyHexagram *createInstance();
	static ClassInfo *initClassInfo();

private:
	int32 _centerX;
	int32 _centerY;
	int32 _size;
	int32 _rotationValue;
};

class SidneyLine : public SidneyPrimitive {
public:
	SidneyLine();
	explicit SidneyLine(int dynamicCtor);
	~SidneyLine() override;

	bool isPoint() override;
	bool isLine() override;
	bool isCircle() override;
	bool isSquare() override;
	bool isGrid() override;
	bool isHexagram() override;
	bool containsPoint(const Point *point) override;
	void draw(GSurface *surface, int collisionPass, int selected) override;

	void setEndPoints(const Point *start, const Point *end);

	int32 getStartX() const { return _startX; }
	int32 getStartY() const { return _startY; }
	int32 getEndX() const { return _endX; }
	int32 getEndY() const { return _endY; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyLine *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static SidneyLine *createInstance();
	static ClassInfo *initClassInfo();

private:
	int32 _startX;
	int32 _startY;
	int32 _endX;
	int32 _endY;
};

class SidneyPoint : public SidneyPrimitive {
public:
	SidneyPoint();
	explicit SidneyPoint(int dynamicCtor);
	~SidneyPoint() override;

	bool isPoint() override;
	bool isLine() override;
	bool isCircle() override;
	bool isSquare() override;
	bool isGrid() override;
	bool isHexagram() override;
	bool containsPoint(const Point *point) override;
	void setPosition(const Point *point) override;
	void setPosition(int32 x, int32 y) override;
	void moveBy(int32 deltaX, int32 deltaY) override;
	void draw(GSurface *surface, int collisionPass, int selected) override;
	Point *getPosition(Point *result) override;

	void setPoint(int32 x, int32 y);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyPoint *object, Persist *persist, int version);
	static SidneyPoint *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Point _point;
};

class SidneySerpent : public SidneyPrimitive {
public:
	SidneySerpent();
	explicit SidneySerpent(int dynamicCtor);
	~SidneySerpent() override;

	bool isPoint() override;
	bool isLine() override;
	bool isCircle() override;
	bool isSquare() override;
	bool isGrid() override;
	bool isHexagram() override;
	bool containsPoint(const Point *point) override;
	void setPosition(const Point *point) override;
	void setPosition(int32 x, int32 y) override;
	void moveBy(int32 deltaX, int32 deltaY) override;
	void draw(GSurface *surface, int collisionPass, int selected) override;
	virtual Point *getSize(Point *result);

	void drawSprite(const GAutoSprite *destination);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneySerpent *object, Persist *persist, int version);
	static SidneySerpent *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Point _position;
	int _largeSerpent;
	int _smallSerpent;
};

class SidneySquare : public SidneyPrimitive {
public:
	SidneySquare();
	explicit SidneySquare(int dynamicCtor);
	~SidneySquare() override;

	bool isPoint() override;
	bool isLine() override;
	bool isCircle() override;
	bool isSquare() override;
	bool isGrid() override;
	bool isHexagram() override;
	bool containsPoint(const Point *point) override;
	void setPosition(const Point *point) override;
	void setPosition(int32 x, int32 y) override;
	void moveBy(int32 deltaX, int32 deltaY) override;
	void draw(GSurface *surface, int collisionPass, int selected) override;
	Point *getPosition(Point *result) override;
	virtual Point *getSize(Point *result);

	void getCorners(Vec2 *corners);
	void setSquare(int32 centerX, int32 centerY, int32 width, int32 height);
	void setSize(int32 width, int32 height);
	void setRotation(int rotation);

	int getRotation() const { return _rotation; }
	int isSizeLocked() const { return _sizeLocked; }
	void setSizeLocked(int locked) { _sizeLocked = locked; }
	int isPositionLocked() const { return _positionLocked; }
	void setPositionLocked(int locked) { _positionLocked = locked; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneySquare *object, Persist *persist, int version);
	static SidneySquare *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Point _center;
	int32 _width;
	int32 _height;
	int _rotation;
	int _sizeLocked;
	int _positionLocked;
};

class SidneyTheSite : public SidneyPrimitive {
public:
	SidneyTheSite();
	explicit SidneyTheSite(int dynamicCtor);
	~SidneyTheSite() override;

	bool isPoint() override;
	bool isLine() override;
	bool isCircle() override;
	bool isSquare() override;
	bool isGrid() override;
	bool isHexagram() override;
	bool containsPoint(const Point *point) override;
	void setPosition(const Point *point) override;
	void setPosition(int32 x, int32 y) override;
	void moveBy(int32 deltaX, int32 deltaY) override;
	void draw(GSurface *surface, int collisionPass, int selected) override;
	virtual Point *getSize(Point *result);

	void drawSprites(const GAutoSprite *destination);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyTheSite *object, Persist *persist, int version);
	static SidneyTheSite *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Point _position;
	int _largeThe;
	int _largeSite;
	int _smallThe;
	int _smallSite;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_PRIMITIVES_H

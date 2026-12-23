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

#ifndef GK3_SIDNEY_SIDNEY_SQUARE_H
#define GK3_SIDNEY_SIDNEY_SQUARE_H

#include "gk3/sidney/sidney_primitive.h"

namespace Gk3 {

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

private:
	Point _center;
	int32 _width;
	int32 _height;
	int _rotation;
	int _sizeLocked;
	int _positionLocked;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_SQUARE_H

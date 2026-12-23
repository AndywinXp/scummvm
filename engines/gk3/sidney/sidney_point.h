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

#ifndef GK3_SIDNEY_SIDNEY_POINT_H
#define GK3_SIDNEY_SIDNEY_POINT_H

#include "gk3/sidney/sidney_primitive.h"

namespace Gk3 {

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

private:
	Point _point;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_POINT_H

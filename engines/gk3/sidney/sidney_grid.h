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

#ifndef GK3_SIDNEY_SIDNEY_GRID_H
#define GK3_SIDNEY_SIDNEY_GRID_H

#include "gk3/sidney/sidney_primitive.h"

namespace Gk3 {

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
	static SidneyGrid *createInstance();
	static ClassInfo *initClassInfo();

private:
	int _gridType;
	int32 _size;
	int32 _divisions;
	Point _center;
	int _rotation;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_GRID_H

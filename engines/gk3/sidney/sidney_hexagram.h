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

#ifndef GK3_SIDNEY_SIDNEY_HEXAGRAM_H
#define GK3_SIDNEY_SIDNEY_HEXAGRAM_H

#include "gk3/sidney/sidney_primitive.h"

namespace Gk3 {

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
	static SidneyHexagram *createInstance();
	static ClassInfo *initClassInfo();

private:
	int32 _centerX;
	int32 _centerY;
	int32 _size;
	int32 _rotationValue;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_HEXAGRAM_H

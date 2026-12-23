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

#ifndef GK3_SIDNEY_SIDNEY_LINE_H
#define GK3_SIDNEY_SIDNEY_LINE_H

#include "gk3/sidney/sidney_primitive.h"

namespace Gk3 {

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
	static SidneyLine *createInstance();
	static ClassInfo *initClassInfo();

private:
	int32 _startX;
	int32 _startY;
	int32 _endX;
	int32 _endY;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_LINE_H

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

#ifndef GK3_GAME_PATH_SEGMENT_H
#define GK3_GAME_PATH_SEGMENT_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/point.h"
#include "gk3/game/std_deque.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class PathSegment {
public:
	PathSegment();
	explicit PathSegment(int dynamicCtor);
	~PathSegment();

	void setName(const Common::String &name) { _segmentName = name; }
	const Common::String &getName() const { return _segmentName; }
	void addPoint(int32 x, int32 y);
	Point getPoint(int index) const;
	int32 getPointCount() const { return _pointList.size(); }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(PathSegment *object, Persist *persist, int version);
	static PathSegment *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Common::String _segmentName;
	StdDeque<Point> _pointList;
};

} // End of namespace Gk3

#endif // GK3_GAME_PATH_SEGMENT_H

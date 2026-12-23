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

#include "gk3/game/path_segment.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

PathSegment::PathSegment() {
}

PathSegment::PathSegment(int dynamicCtor) {
}

PathSegment::~PathSegment() {
}

PathSegment *PathSegment::createInstance() {
	return new PathSegment(0);
}

void PathSegment::serializeFieldsCallback(PathSegment *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void PathSegment::serializeFields(Persist *persist, int version) {
	Persist::persistString(persist, "segmentName", &_segmentName);
	persist->persistDeque("pointList", &_pointList, 1);
}

void PathSegment::addPoint(int32 x, int32 y) {
	_pointList.push_back(Point(x, y));
}

Point PathSegment::getPoint(int index) const {
	if (index < 0 || (uint32)index >= _pointList.size()) {
		warning("PathSegment::getPoint(): index %d out of range", index);
		return Point(0, 0);
	}

	return _pointList[index];
}

} // End of namespace Gk3

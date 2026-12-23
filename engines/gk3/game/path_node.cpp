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

#include "gk3/game/path_link.h"
#include "gk3/game/path_node.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

PathNode::PathNode() : _location(0, 0) {
}

PathNode::PathNode(int dynamicCtor) : _location(0, 0) {
}

PathNode::~PathNode() {
	for (uint32 i = 0; i < _linkList.size(); i++)
		delete _linkList[i];

	_linkList.clear();
}

PathNode *PathNode::createInstance() {
	return new PathNode(0);
}

void PathNode::serializeFieldsCallback(PathNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void PathNode::serializeFields(Persist *persist, int version) {
	const Point defaultOrigin(0, 0);

	Persist::persistString(persist, "locationName", &_locationName);
	Persist::persistPointOrBytes(persist, "location", &_location.x, &defaultOrigin.x);
	persist->persistPointerDeque("linkList", &_linkList, false, "PathLink");
}

void PathNode::setLocation(int32 x, int32 y) {
	_location.x = x;
	_location.y = y;
}

PathLink *PathNode::findLink(const Common::String &name) const {
	for (uint32 i = 0; i < _linkList.size(); i++) {
		if (name.equalsIgnoreCase(_linkList[i]->getDestinationNode()))
			return _linkList[i];
	}

	return nullptr;
}

} // End of namespace Gk3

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

#include "gk3/game/walk_to_node.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

WalkToNode::WalkToNode(const char *position) : ScrNode(kScrNodeWalkTo), _position(position), _point(Vec3::zero) {
}

WalkToNode::WalkToNode(float x, float y, float z) : ScrNode(kScrNodeWalkTo) {
	_point.x = x;
	_point.y = y;
	_point.z = z;
}

WalkToNode::WalkToNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _point(Vec3::zero) {
}

WalkToNode::~WalkToNode() {
}

WalkToNode *WalkToNode::createInstance() {
	return new WalkToNode(0u);
}

void WalkToNode::serializeFieldsCallback(WalkToNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void WalkToNode::serializeFields(Persist *persist, int version) {
	const Vec3 defaultPoint = Vec3::zero;

	Persist::persistString(persist, "msPos", &_position);
	Persist::persistVec3(persist, "mg3Pos", &_point, &defaultPoint);
}

} // End of namespace Gk3

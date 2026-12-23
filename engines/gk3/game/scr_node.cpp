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

#include "gk3/game/scr_node.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ScrNode::ScrNode(int nodeType) : _nodeType(nodeType), _next(nullptr), _prev(nullptr) {
}

ScrNode::ScrNode(uint32 dynamicCtor) : _nodeType(0), _next(nullptr), _prev(nullptr) {
}

ScrNode::~ScrNode() {
}

ScrNode *ScrNode::createInstance() {
	return new ScrNode(0u);
}

void ScrNode::serializeFieldsCallback(ScrNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ScrNode::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	Persist::persistValue(persist, "mNodeType", &_nodeType, &defaultZeroInt);
	persist->persistInstanceReference("mpNext", (void **)&_next, ClassInfo::findByName("ScrNode"));
	persist->persistInstanceReference("mpPrev", (void **)&_prev, ClassInfo::findByName("ScrNode"));
}

} // End of namespace Gk3

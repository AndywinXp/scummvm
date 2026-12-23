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

#include "gk3/game/reset_ipos_node.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ResetIPOSNode::ResetIPOSNode(const char *position) : ScrNode(kScrNodeResetIPos), _position(position) {
}

ResetIPOSNode::ResetIPOSNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
}

ResetIPOSNode::~ResetIPOSNode() {
}

ResetIPOSNode *ResetIPOSNode::createInstance() {
	return new ResetIPOSNode(0u);
}

void ResetIPOSNode::serializeFieldsCallback(ResetIPOSNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ResetIPOSNode::serializeFields(Persist *persist, int version) {
	Persist::persistString(persist, "msPos", &_position);
}

} // End of namespace Gk3

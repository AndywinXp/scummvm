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

#include "gk3/game/if_node.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

IfNode::IfNode(int reg, int comparison, int value, const char *label) : ScrNode(kScrNodeIf), _label(label), _reg(reg), _comparison(comparison), _value(value), _target(nullptr) {
}

IfNode::IfNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _reg(0), _comparison(0), _value(0), _target(nullptr) {
}

IfNode::~IfNode() {
}

IfNode *IfNode::createInstance() {
	return new IfNode(0u);
}

void IfNode::serializeFieldsCallback(IfNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void IfNode::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const uint32 defaultZeroUnsigned = 0;

	Persist::persistValue(persist, "mReg", &_reg, &defaultZeroInt);
	Persist::persistValue(persist, "mCmp", &_comparison, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mVal", &_value, &defaultZeroInt);
	Persist::persistString(persist, "msLabel", &_label);
	persist->persistInstanceReference("mpTarget", (void **)&_target, ClassInfo::findByName("ScrNode"));
}

} // End of namespace Gk3

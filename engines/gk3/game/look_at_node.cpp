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

#include "gk3/game/look_at_node.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

LookAtNode::LookAtNode(const char *noun, const char *lookSpec, float duration) : ScrNode(kScrNodeLookAt), _lookSpec(lookSpec), _noun(noun), _duration(duration) {
}

LookAtNode::LookAtNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _duration(0.0f) {
}

LookAtNode::~LookAtNode() {
}

LookAtNode *LookAtNode::createInstance() {
	return new LookAtNode(0u);
}

void LookAtNode::serializeFieldsCallback(LookAtNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LookAtNode::serializeFields(Persist *persist, int version) {
	const float defaultZeroFloat = 0.0f;

	Persist::persistString(persist, "mNoun", &_noun);
	Persist::persistString(persist, "mLookSpec", &_lookSpec);
	Persist::persistValue(persist, "mDuration", &_duration, &defaultZeroFloat);
}

} // End of namespace Gk3

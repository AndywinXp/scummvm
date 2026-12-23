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

#include "gk3/gk3.h"
#include "gk3/game/anim_node.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

AnimNode::AnimNode(const char *animName, int randFreq, bool allowMove, int reg) : ScrNode(kScrNodeAnim), _anim(0) {
	_anim = g_engine->loadAnimHandle(animName, -1, 1);
	_randFreq = randFreq;
	_allowMove = allowMove;
	_reg = reg;
}

AnimNode::AnimNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _anim(0), _randFreq(0), _allowMove(false), _reg(0) {
}

AnimNode::~AnimNode() {
}

AnimNode *AnimNode::createInstance() {
	return new AnimNode(0u);
}

void AnimNode::serializeFieldsCallback(AnimNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AnimNode::serializeFields(Persist *persist, int version) {
	const int defaultAnimRef = 0;
	const int32 defaultZeroInt = 0;
	const bool defaultFalse = false;

	persist->persistAnimHandle("mhAnim", &_anim, &defaultAnimRef);
	Persist::persistValue(persist, "mRandFreq", &_randFreq, &defaultZeroInt);
	Persist::persistBool(persist, "mbAllowMove", &_allowMove, &defaultFalse);
	Persist::persistValue(persist, "mReg", &_reg, &defaultZeroInt);
}

} // End of namespace Gk3

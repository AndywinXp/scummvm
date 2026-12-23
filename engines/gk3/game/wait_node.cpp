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

#include "gk3/game/wait_node.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

WaitNode::WaitNode(int timerMin, int timerMax, int randFreq, bool safe) : ScrNode(kScrNodeWait), _timerMin(timerMin), _timerMax(timerMax), _randFreq(randFreq), _safe(safe) {
}

WaitNode::WaitNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _timerMin(0), _timerMax(0), _randFreq(0), _safe(false) {
}

WaitNode::~WaitNode() {
}

WaitNode *WaitNode::createInstance() {
	return new WaitNode(0u);
}

void WaitNode::serializeFieldsCallback(WaitNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void WaitNode::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const bool defaultFalse = false;

	Persist::persistValue(persist, "mTimerMin", &_timerMin, &defaultZeroInt);
	Persist::persistValue(persist, "mTimerMax", &_timerMax, &defaultZeroInt);
	Persist::persistValue(persist, "mRandFreq", &_randFreq, &defaultZeroInt);
	Persist::persistBool(persist, "mbSafe", &_safe, &defaultFalse);
}

} // End of namespace Gk3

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

#include "gk3/gk3.h"
#include "gk3/game/choose_walk_node.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ChooseWalkNode::ChooseWalkNode(const Common::Array<Common::String> &positions) : ScrNode(kScrNodeChooseWalk), _positions(positions), _lastIndex(-1) {
}

ChooseWalkNode::ChooseWalkNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _lastIndex(0) {
}

ChooseWalkNode::~ChooseWalkNode() {
}

ChooseWalkNode *ChooseWalkNode::createInstance() {
	return new ChooseWalkNode(0u);
}

void ChooseWalkNode::serializeFieldsCallback(ChooseWalkNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ChooseWalkNode::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	persist->serializeStringVector("mlPositions", &_positions, 1);
	Persist::persistValue(persist, "mLastIndex", &_lastIndex, &defaultZeroInt);
}

int ChooseWalkNode::randomInRange(int low, int high) {
	int range = high - low + 1;
	if (range == 0) {
		warning("ChooseWalkNode::randomInRange(): the range is empty");
		return low;
	}

	int value = low + g_engine->getRandomValue() % range;
	if (high < value)
		value = high;

	if (low >= value)
		value = low;

	return value;
}

const Common::String *ChooseWalkNode::pickPosition() {
	if (_positions.empty()) {
		warning("ChooseWalkNode::pickPosition(): the node has no positions");
		return nullptr;
	}

	int index = randomInRange(0, (int)_positions.size() - 1);
	if (index == _lastIndex) {
		if (index)
			index--;
		else
			index = 1;
	}

	_lastIndex = index;

	if (index >= (int)_positions.size()) {
		warning("ChooseWalkNode::pickPosition(): the position index %d is out of range", index);
		return nullptr;
	}

	return &_positions[index];
}

} // End of namespace Gk3

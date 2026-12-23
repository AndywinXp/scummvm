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

#include "gk3/game/actor.h"
#include "gk3/game/anim_record.h"
#include "gk3/game/anim_record_array.h"

namespace Gk3 {

AnimRecordArray::AnimRecordArray() : PtrArray(20) {
	setOwnsItems(true);
}

AnimRecordArray::~AnimRecordArray() {
	if (getOwnsItems())
		deleteAll();
}

void AnimRecordArray::deleteItem(void *item) {
	delete static_cast<AnimRecord *>(item);
}

int AnimRecordArray::indexOfHandle(int handle) {
	for (int32 i = 0; i < getCount(); i++) {
		AnimRecord *record = static_cast<AnimRecord *>(*elementAt(i));
		if (record && record->getHandle() == handle)
			return i;
	}

	return -1;
}

int AnimRecordArray::indexOfHandleAndType(int handle, bool isMorph) {
	for (int32 i = 0; i < getCount(); i++) {
		AnimRecord *record = static_cast<AnimRecord *>(*elementAt(i));
		if (record && record->getHandle() == handle && record->isMorph() == isMorph)
			return i;
	}

	return -1;
}

int AnimRecordArray::indexOfId(int id) {
	for (int32 i = 0; i < getCount(); i++) {
		AnimRecord *record = static_cast<AnimRecord *>(*elementAt(i));
		if (record && record->getId() == id)
			return i;
	}

	return -1;
}

int AnimRecordArray::indexOfActor(Actor *actor) {
	return indexOfModelName(actor->getName());
}

int AnimRecordArray::indexOfModelName(const char *modelName) {
	for (int32 i = 0; i < getCount(); i++) {
		AnimRecord *record = static_cast<AnimRecord *>(*elementAt(i));
		if (record && record->hasModelName(modelName))
			return i;
	}

	return -1;
}

} // End of namespace Gk3

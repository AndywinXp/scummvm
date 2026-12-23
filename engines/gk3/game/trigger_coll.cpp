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
#include "gk3/base/notify.h"
#include "gk3/game/trigger.h"
#include "gk3/game/trigger_coll.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

TriggerColl::TriggerColl() {
}

TriggerColl::TriggerColl(int dynamicCtor) {
}

TriggerColl::~TriggerColl() {
}

TriggerColl *TriggerColl::createInstance() {
	return new TriggerColl(0);
}

void TriggerColl::serializeFieldsCallback(TriggerColl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void TriggerColl::serializeFields(Persist *persist, int version) {
	persist->persistPointerDeque("This", &_triggers, false, "Trigger");
}

Trigger *TriggerColl::findByNoun(int noun) {
	for (uint32 i = 0; i < _triggers.size(); i++) {
		if (_triggers[i]->getNoun() == noun)
			return _triggers[i];
	}

	return nullptr;
}

void TriggerColl::removeByNoun(int noun) {
	for (uint32 i = 0; i < _triggers.size(); i++) {
		if (_triggers[i]->getNoun() == noun)
			_triggers.remove_at(i);
	}
}

Trigger *TriggerColl::findTriggerAt(const Vec2 *posXZ) {
	for (uint32 i = 0; i < _triggers.size(); i++) {
		if (_triggers[i]->isActiveAt(posXZ))
			return _triggers[i];
	}

	return nullptr;
}

Trigger *TriggerColl::notifyTriggerAt(const Vec2 *posXZ) {
	Trigger *trigger = findTriggerAt(posXZ);
	if (!trigger)
		return nullptr;

	Notify notify(trigger->getHandle(), 1);

	g_engine->postNotify(&notify);
	return trigger;
}

} // End of namespace Gk3

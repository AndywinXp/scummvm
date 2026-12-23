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
#include "gk3/game/generic_action.h"
#include "gk3/game/generic_action_fsm.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

GenericActionFSM::GenericActionFSM(int dynamicCtor) : GenericFSM(dynamicCtor) {
}

GenericActionFSM::~GenericActionFSM() {
}

GenericActionFSM *GenericActionFSM::createInstance() {
	return new GenericActionFSM(0);
}

void GenericActionFSM::serializeFieldsCallback(GenericActionFSM *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GenericActionFSM::serializeFields(Persist *persist, int version) {
	persistActions(persist, "mActions", kScopeMember);
}

bool GenericActionFSM::persistActions(Persist *persist, const char *name, int32 kind) {
	PersistScope scope(persist, name, kind);
	int32 count = (int32)_actions.size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("GenericActionFSM::persistActions(): negative count %d", count);
		count = 0;
	}

	_actions.resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);
		GenericAction *action = _actions[index].get();
		if (!persist->persistInstanceReference(key.c_str(), (void **)&action, ClassInfo::findByName("SRepRttiBase")))
			result = false;

		if (action != _actions[index].get())
			_actions[index].reset(action);
	}

	return result;
}

void GenericActionFSM::executeState(int state, int code) {
	if (state < 0 || state >= (int)_actions.size()) {
		warning("GenericActionFSM::executeState(): state %d out of range", state);
		return;
	}

	_actions[state]->execute(code);
}

} // End of namespace Gk3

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
#include "gk3/game/generic_fsm.h"
#include "gk3/game/generics.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

Generics::Generics() : _timers(20) {
}

Generics::Generics(int dynamicCtor) : _timers(20), _waiter(dynamicCtor) {
}

Generics::~Generics() {
}

Generics *Generics::createInstance() {
	return new Generics(0);
}

void Generics::serializeFieldsCallback(Generics *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Generics::serializeFields(Persist *persist, int version) {
	persist->persistTimerArray("mTimers", &_timers, false);
	persist->logMember(this, ClassInfo::findByName("Generics"), &_waiter, ClassInfo::findByName("GenericWaiter"));
	persistFsms(persist, "mFSMs", kScopeMember);
	Persist::persistString(persist, "mLastDialogue", &_lastDialogue);
}

bool Generics::persistFsms(Persist *persist, const char *name, int32 kind) {
	PersistScope scope(persist, name, kind);
	int32 count = (int32)_fsms.size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("Generics::persistFsms(): negative count %d", count);
		count = 0;
	}

	_fsms.resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);
		GenericFSM *fsm = _fsms[index].get();
		if (!persist->persistInstanceReference(key.c_str(), (void **)&fsm, ClassInfo::findByName("SRepRttiBase")))
			result = false;

		if (fsm != _fsms[index].get())
			_fsms[index].reset(fsm);
	}

	return result;
}

void Generics::removeFSM(GenericFSM *fsm) {
	for (uint32 i = 0; i < _fsms.size(); i++) {
		if (_fsms[i].get() == fsm) {
			_fsms.remove_at(i);
			return;
		}
	}

	warning("Generics::removeFSM(): the state machine is not in the list");
}

} // End of namespace Gk3

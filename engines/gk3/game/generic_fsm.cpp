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
#include "gk3/game/generic_fsm.h"
#include "gk3/game/generics.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

GenericFSM::GenericFSM(int dynamicCtor) : GNotifyTarget(dynamicCtor) {
	_extNotify.setTarget(0);
	_extNotify.setCode(0);
}

GenericFSM::~GenericFSM() {
}

void GenericFSM::serializeFieldsCallback(GenericFSM *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GenericFSM::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mState", &_state, &defaultZero);
	Persist::persistValue(persist, "mNumStates", &_numStates, &defaultZero);
	_extNotify.persistWithoutAutoSend(persist, "mExtNotify");
}

void GenericFSM::onNotifyTarget(int code) {
	int state = _state;
	_state = state + 1;
	executeState(state, code);

	if (_state == _numStates) {
		g_engine->postNotify(&_extNotify);
		g_engine->getApp()->getGenerics()->removeFSM(this);
	}
}

} // End of namespace Gk3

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
#include "gk3/game/game_state.h"
#include "gk3/game/generic_waiter.h"
#include "gk3/game/generic_waiter_action.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

GenericWaiter::GenericWaiter() : BroadcastTarget(), GNotifyTarget() {
	_action = nullptr;
	_state = 0;
}

GenericWaiter::GenericWaiter(int dynamicCtor) : BroadcastTarget(dynamicCtor), GNotifyTarget(dynamicCtor) {
	_action = nullptr;
}

GenericWaiter::~GenericWaiter() {
	delete _action;
}

GenericWaiter *GenericWaiter::createInstance() {
	return new GenericWaiter(0);
}

void GenericWaiter::serializeFieldsCallback(GenericWaiter *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GenericWaiter::serializeFields(Persist *persist, int version) {
	const uint32 defaultZero = 0;

	Persist::persistValue(persist, "mState", &_state, &defaultZero);
	persist->persistInstanceReference("mAction", (void **)&_action, ClassInfo::findByName("GenericWaiterAction"));
}

void GenericWaiter::wait(GenericWaiterAction *action) {
	if (_action != action) {
		delete _action;
		_action = action;
	}

	if (!_state) {
		_state = 1;

		if (tryExecute())
			g_engine->getApp()->getInterfaceMgr()->getPausingGlobalLayer()->addBroadcastTargetLast(this, true);
	}
}

bool GenericWaiter::tryExecute() {
	bool pending = true;

	if (!g_engine->getApp()->getGameState()->isStateOneOrTwo()) {
		_state = 2;
		pending = false;

		Notify notify(getHandle(), 0);
		_action->execute(&notify);
	}

	return pending;
}

void GenericWaiter::update(uint32 now) {
	if (!tryExecute())
		g_engine->getApp()->getInterfaceMgr()->getPausingGlobalLayer()->removeBroadcastTarget(this);
}

void GenericWaiter::onNotifyTarget(int code) {
	delete _action;
	_action = nullptr;
	_state = 0;
}

} // End of namespace Gk3

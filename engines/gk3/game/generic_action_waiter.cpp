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
#include "gk3/game/action_mgr.h"
#include "gk3/game/generic_action_waiter.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

GenericActionWaiter::GenericActionWaiter(int dynamicCtor) : GenericWaiterAction(dynamicCtor), GNotifyTarget(dynamicCtor) {
	_notify.setTarget(0);
	_notify.setCode(0);
	_waitNotify.setTarget(0);
	_waitNotify.setCode(0);
}

GenericActionWaiter::~GenericActionWaiter() {
}

GenericActionWaiter *GenericActionWaiter::createInstance() {
	return new GenericActionWaiter(0);
}

void GenericActionWaiter::serializeFieldsCallback(GenericActionWaiter *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GenericActionWaiter::serializeFields(Persist *persist, int version) {
	_notify.persistWithoutAutoSend(persist, "mNotify");
	_waitNotify.persistWithoutAutoSend(persist, "mWaitNotify");
	Persist::persistString(persist, "mSheepCommand", &_sheepCommand);
}

void GenericActionWaiter::execute(const Notify *notify) {
	if (notify) {
		_waitNotify.setTarget(notify->getTarget());
		_waitNotify.setCode(notify->getCode());
	} else {
		_waitNotify.setTarget(0);
		_waitNotify.setCode(0);
	}

	Notify self(getHandle(), 0);
	g_engine->getApp()->getActionMgr()->playSheepScript(_sheepCommand.c_str(), false, &self);
}

void GenericActionWaiter::onNotifyTarget(int code) {
	g_engine->postNotify(&_notify);
	g_engine->postNotify(&_waitNotify);
}

} // End of namespace Gk3

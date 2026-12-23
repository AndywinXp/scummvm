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
#include "gk3/game/generic_warper.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

GenericWarper::GenericWarper(int location, int timeBlock, bool force, const Notify *notify) : GenericWaiterAction(), GNotifyTarget() {
	_notify.setTarget(0);
	_notify.setCode(0);
	_waitNotify.setTarget(0);
	_waitNotify.setCode(0);
	_location = location;
	_timeBlock = timeBlock;
	_force = force;

	if (notify) {
		_notify.setTarget(notify->getTarget());
		_notify.setCode(notify->getCode());
	} else {
		_notify.setTarget(0);
		_notify.setCode(0);
	}

	_waitNotify.setTarget(0);
	_waitNotify.setCode(0);
}

GenericWarper::GenericWarper(int dynamicCtor) : GenericWaiterAction(dynamicCtor), GNotifyTarget(dynamicCtor) {
	_notify.setTarget(0);
	_notify.setCode(0);
	_waitNotify.setTarget(0);
	_waitNotify.setCode(0);
}

GenericWarper::~GenericWarper() {
}

GenericWarper *GenericWarper::createInstance() {
	return new GenericWarper(0);
}

void GenericWarper::serializeFieldsCallback(GenericWarper *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GenericWarper::serializeFields(Persist *persist, int version) {
	const int defaultLocation = 0;
	const int defaultTimeBlock = 0;
	const bool defaultFalse = false;

	persist->persistLocationName("mLocation", &_location, &defaultLocation);
	persist->persistTimeBlockText("mTimeBlock", &_timeBlock, &defaultTimeBlock);
	Persist::persistBool(persist, "mForce", &_force, &defaultFalse);
	_notify.persistWithoutAutoSend(persist, "mNotify");
	_waitNotify.persistWithoutAutoSend(persist, "mWaitNotify");
}

void GenericWarper::execute(const Notify *notify) {
	if (notify) {
		_waitNotify.setTarget(notify->getTarget());
		_waitNotify.setCode(notify->getCode());
	} else {
		_waitNotify.setTarget(0);
		_waitNotify.setCode(0);
	}

	StageMgr *stageMgr = g_engine->getApp()->getStageMgr();
	int location = _location;
	if (!location)
		location = stageMgr->getCurrentLocation();

	int timeBlock = _timeBlock;
	if (!timeBlock)
		timeBlock = stageMgr->getCurrentTime();

	Notify self(getHandle(), 0);
	stageMgr->setLocation(location, timeBlock, _force, &self);
}

void GenericWarper::onNotifyTarget(int code) {
	g_engine->postNotify(&_notify);
	g_engine->postNotify(&_waitNotify);
}

} // End of namespace Gk3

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

#include "gk3/game/c_script.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

CScript::CScript(int initState, const Notify *extNotify, Layer *timeSource) {
	ClassInfo::registerObject("CScript", this);

	if (!timeSource)
		timeSource = InterfaceMgr::getTopOrPendingLayer();

	timeSource->addBroadcastTargetFirst(this, true);
	_initState = initState - 1;
	_extNotify.assignFrom(extNotify);
	_extNotify.setAutoSend(false);
	_timeSource = timeSource;
	_state = _initState;
	_scriptNotify.setTarget(getHandle());
	_scriptNotify.setCode(1);
	_targetTime = 0;
	_status = 0;
}

CScript::CScript(int dynamicCtor) : GNotifyTarget(dynamicCtor), BroadcastTarget(dynamicCtor) {
	ClassInfo::registerObject("CScript", this);
	_initState = 0;
	_timeSource = nullptr;
	_targetTime = 0;
	_status = 0;
	_state = 0;
	_scriptNotify.setTarget(0);
	_scriptNotify.setCode(0);
}

CScript::~CScript() {
	ClassInfo::unregisterObject("CScript", this);

	if (_timeSource)
		_timeSource->removeBroadcastTarget(this);
	else
		warning("CScript::~CScript(): no time source layer");

	_extNotify.postAndAssign(nullptr);
}

ClassInfo *CScript::initClassInfo() {
	static const char *const parents[] = {"GNotifyTarget", "BroadcastTarget"};

	return new ClassInfo("CScript", 2, 64, 500, nullptr, reinterpret_cast<PersistCallbackFunction>(&CScript::serializeFieldsCallback), nullptr, 2, parents);
}

void CScript::serializeFieldsCallback(CScript *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CScript::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const uint32 defaultZeroUnsigned = 0;

	Persist::persistValue(persist, "mInitState", &_initState, &defaultZeroInt);
	_extNotify.persist(persist, "mExtNotify");
	persist->persistInstanceReference("mTimeSource", (void **)&_timeSource, ClassInfo::findByName("Layer"));
	Persist::persistValue(persist, "mTgtTime", &_targetTime, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mStatus", &_status, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mState", &_state, &defaultZeroInt);
	_scriptNotify.persistWithoutAutoSend(persist, "mScrNotify");
}

Notify *CScript::getNotifyHandle(Notify *out) const {
	out->setTarget(_scriptNotify.getTarget());
	out->setCode(_scriptNotify.getCode());
	return out;
}

void CScript::start() {
	if (_status == 1 || _status == 2)
		stop();

	_state = _initState;
	_status = 1;
	advance();
}

void CScript::stop() {
	_status = 0;
	_state = _initState;
	clearWakeTime();
}

void CScript::pause() {
	if (_status == 1) {
		_status = 2;
		clearWakeTime();
	}
}

void CScript::resume() {
	if (_status == 2) {
		_status = 1;
		advance();
	}
}

int CScript::setWakeDelay(int milliseconds) {
	_targetTime = milliseconds + _timeSource->getTime();
	return _targetTime;
}

int CScript::setWakeDelaySeconds(int seconds) {
	return setWakeDelay(1000 * seconds);
}

void CScript::clearWakeTime() {
	_targetTime = 0;
}

bool CScript::isRunning() {
	return _status == 1;
}

bool CScript::isPaused() {
	return _status == 2;
}

void CScript::update(uint32 now) {
	if (_targetTime != 0 && now > _targetTime)
		onNotifyTarget(2);
}

void CScript::onNotifyTarget(int code) {
	if (code == 2) {
		_targetTime = 0;
		advance();
	} else if (code == 1) {
		advance();
	}
}

void CScript::advance() {
	if (_status == 1) {
		_state++;

		if (runStep(_state) == 3)
			_extNotify.postAndClear();
	}
}

} // End of namespace Gk3

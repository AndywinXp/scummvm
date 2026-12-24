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
#include "gk3/base/notify_targets.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/game_state.h"
#include "gk3/game/generic_fsm.h"
#include "gk3/game/generics.h"
#include "gk3/game/stage.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"

namespace Gk3 {

GenericFSM::GenericFSM(int dynamicCtor) : GNotifyTarget(dynamicCtor) {
	ClassInfo::registerObject("GenericFSM", this);
	_extNotify.setTarget(0);
	_extNotify.setCode(0);
}

GenericFSM::~GenericFSM() {
	ClassInfo::unregisterObject("GenericFSM", this);
}

ClassInfo *GenericFSM::initClassInfo() {
	static const char *const parents[] = {"GNotifyTarget"};

	return new ClassInfo("GenericFSM", 1, 28, 500, nullptr, reinterpret_cast<PersistCallbackFunction>(&GenericFSM::serializeFieldsCallback), nullptr, 1, parents);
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

GenericActionFSM::GenericActionFSM(int dynamicCtor) : GenericFSM(dynamicCtor) {
	ClassInfo::registerObject("GenericActionFSM", this);
}

GenericActionFSM::~GenericActionFSM() {
	ClassInfo::unregisterObject("GenericActionFSM", this);
}

ClassInfo *GenericActionFSM::initClassInfo() {
	static const char *const parents[] = {"GenericFSM"};

	return new ClassInfo("GenericActionFSM", 1, 76, 500, reinterpret_cast<CreateInstanceFunction>(&GenericActionFSM::createInstance), reinterpret_cast<PersistCallbackFunction>(&GenericActionFSM::serializeFieldsCallback), nullptr, 1, parents);
}

void *GenericActionFSM::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GenericActionFSM", kInstanceKindHeap);
}

void GenericActionFSM::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

GenericAction::GenericAction() {
	ClassInfo::registerObject("GenericAction", this);
}

GenericAction::~GenericAction() {
	ClassInfo::unregisterObject("GenericAction", this);
}

ClassInfo *GenericAction::initClassInfo() {
	return new ClassInfo("GenericAction", 1, 4, 500, nullptr, nullptr, nullptr, 0, nullptr);
}

void GenericAction::executeDefault() {
	execute(0);
}

GenericWaiterAction::GenericWaiterAction() {
	ClassInfo::registerObject("GenericWaiterAction", this);
}

GenericWaiterAction::GenericWaiterAction(int dynamicCtor) {
	ClassInfo::registerObject("GenericWaiterAction", this);
}

GenericWaiterAction::~GenericWaiterAction() {
	ClassInfo::unregisterObject("GenericWaiterAction", this);
}

ClassInfo *GenericWaiterAction::initClassInfo() {
	return new ClassInfo("GenericWaiterAction", 1, 4, 500, nullptr, nullptr, nullptr, 0, nullptr);
}

GenericWaiter::GenericWaiter() : BroadcastTarget(), GNotifyTarget() {
	ClassInfo::registerObject("GenericWaiter", this);
	_action = nullptr;
	_state = 0;
}

GenericWaiter::GenericWaiter(int dynamicCtor) : BroadcastTarget(dynamicCtor), GNotifyTarget(dynamicCtor) {
	ClassInfo::registerObject("GenericWaiter", this);
	_action = nullptr;
}

GenericWaiter::~GenericWaiter() {
	ClassInfo::unregisterObject("GenericWaiter", this);
	delete _action;
}

ClassInfo *GenericWaiter::initClassInfo() {
	return new ClassInfo("GenericWaiter", 1, 28, 500, reinterpret_cast<CreateInstanceFunction>(&GenericWaiter::createInstance), reinterpret_cast<PersistCallbackFunction>(&GenericWaiter::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *GenericWaiter::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GenericWaiter", kInstanceKindHeap);
}

void GenericWaiter::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

GenericActionWaiter::GenericActionWaiter(int dynamicCtor) : GenericWaiterAction(dynamicCtor), GNotifyTarget(dynamicCtor) {
	ClassInfo::registerObject("GenericActionWaiter", this);
	_notify.setTarget(0);
	_notify.setCode(0);
	_waitNotify.setTarget(0);
	_waitNotify.setCode(0);
}

GenericActionWaiter::~GenericActionWaiter() {
	ClassInfo::unregisterObject("GenericActionWaiter", this);
}

ClassInfo *GenericActionWaiter::initClassInfo() {
	static const char *const parents[] = {"GenericWaiterAction", "GNotifyTarget"};

	return new ClassInfo("GenericActionWaiter", 1, 48, 500, reinterpret_cast<CreateInstanceFunction>(&GenericActionWaiter::createInstance), reinterpret_cast<PersistCallbackFunction>(&GenericActionWaiter::serializeFieldsCallback), nullptr, 2, parents);
}

void *GenericActionWaiter::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GenericActionWaiter", kInstanceKindHeap);
}

void GenericActionWaiter::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

GenericWarper::GenericWarper(int location, int timeBlock, bool force, const Notify *notify) : GenericWaiterAction(), GNotifyTarget() {
	ClassInfo::registerObject("GenericWarper", this);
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
	ClassInfo::registerObject("GenericWarper", this);
	_notify.setTarget(0);
	_notify.setCode(0);
	_waitNotify.setTarget(0);
	_waitNotify.setCode(0);
}

GenericWarper::~GenericWarper() {
	ClassInfo::unregisterObject("GenericWarper", this);
}

ClassInfo *GenericWarper::initClassInfo() {
	static const char *const parents[] = {"GenericWaiterAction", "GNotifyTarget"};

	return new ClassInfo("GenericWarper", 1, 44, 500, reinterpret_cast<CreateInstanceFunction>(&GenericWarper::createInstance), reinterpret_cast<PersistCallbackFunction>(&GenericWarper::serializeFieldsCallback), nullptr, 2, parents);
}

void *GenericWarper::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GenericWarper", kInstanceKindHeap);
}

void GenericWarper::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

Generics::Generics() : _timers(20) {
	ClassInfo::registerObject("Generics", this);
}

Generics::Generics(int dynamicCtor) : _timers(20), _waiter(dynamicCtor) {
	ClassInfo::registerObject("Generics", this);
}

Generics::~Generics() {
	ClassInfo::unregisterObject("Generics", this);
}

ClassInfo *Generics::initClassInfo() {
	return new ClassInfo("Generics", 2, 120, 200, reinterpret_cast<CreateInstanceFunction>(&Generics::createInstance), reinterpret_cast<PersistCallbackFunction>(&Generics::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *Generics::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Generics", kInstanceKindHeap);
}

void Generics::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

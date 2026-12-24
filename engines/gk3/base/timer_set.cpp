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
#include "gk3/base/timers.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

Timer::Timer() : BroadcastTarget() {
	ClassInfo::registerObject("Timer", this);

	_running = false;
	_useTime = 0;
	_autoRestart = false;
	_period = 0;
	_nextUpdate = 0;
	_lockCount = 0;
	_deleteRequested = false;
	_parent = nullptr;
	_registered = false;
}

Timer::Timer(int dynamicCtor) : BroadcastTarget(dynamicCtor) {
	ClassInfo::registerObject("Timer", this);

	_running = false;
	_useTime = 0;
	_autoRestart = false;
	_period = 0;
	_nextUpdate = 0;
	_lockCount = 0;
	_deleteRequested = false;
	_parent = nullptr;
	_registered = false;
}

Timer::~Timer() {
	setParent(nullptr);

	ClassInfo::unregisterObject("Timer", this);
}

Timer *Timer::createInstance() {
	return new Timer(0);
}

ClassInfo *Timer::initClassInfo() {
	static const char *const parents[] = {"BroadcastTarget"};

	return new ClassInfo("Timer", 2, 52, 500, reinterpret_cast<CreateInstanceFunction>(&Timer::createInstance), reinterpret_cast<PersistCallbackFunction>(&Timer::serializeFieldsCallback), nullptr, 1, parents);
}

void *Timer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Timer", kInstanceKindHeap);
}

void Timer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

void Timer::destroy() {
	if (_lockCount)
		_deleteRequested = true;
	else
		delete this;
}

void Timer::update(uint32 now) {
	_lockCount++;

	if (_running && _isActive) {
		uint32 currentTime = 0;
		bool known = true;

		switch (_useTime) {
		case 0:
			currentTime = now;
			break;
		case 1:
			currentTime = g_engine->getTime();
			break;
		case 2:
			currentTime = g_engine->getSystemTime();
			break;
		default:
			known = false;
			break;
		}

		if (known && _nextUpdate <= currentTime) {
			uint32 nextUpdate = _nextUpdate;

			onExpired(nextUpdate, now);

			if (_notify.isValid())
				g_engine->postNotify(&_notify);

			if (_autoRestart) {
				uint32 next = _nextUpdate + _period;
				if (next < now)
					next = now;

				_nextUpdate = next;
			} else {
				stop();
			}
		}
	}

	releaseLock();
}

void Timer::onExpired(uint32 nextUpdate, uint32 now) {
}

void Timer::start() {
	if (_running)
		return;

	if (_parent) {
		_parent->addBroadcastTargetLast(this, true);
		_registered = true;
	}

	_running = true;
	_nextUpdate = _period;

	switch (_useTime) {
	case 0:
		_nextUpdate += g_engine->getLayerTime();
		break;
	case 1:
		_nextUpdate += g_engine->getTime();
		break;
	case 2:
		_nextUpdate += g_engine->getSystemTime();
		break;
	default:
		break;
	}
}

void Timer::stop() {
	if (!_running)
		return;

	if (_registered) {
		if (_parent)
			_parent->removeBroadcastTarget(this);
		else
			warning("Timer::stop(): registered without a parent");

		_registered = false;
	}

	_running = false;
}

void Timer::restart() {
	if (!_running) {
		start();
		return;
	}

	_nextUpdate = _period;

	switch (_useTime) {
	case 0:
		_nextUpdate += g_engine->getLayerTime();
		break;
	case 1:
		_nextUpdate += g_engine->getTime();
		break;
	case 2:
		_nextUpdate += g_engine->getSystemTime();
		break;
	default:
		break;
	}
}

void Timer::setParent(ParentControl *parent) {
	if (_parent == parent)
		return;

	if (_registered) {
		if (_parent)
			_parent->removeBroadcastTarget(this);
		else
			warning("Timer::setParent(): registered without a parent");

		_parent = parent;

		if (parent)
			parent->addBroadcastTargetLast(this, true);
	} else {
		_parent = parent;
	}
}

void Timer::setParentToDefaultTimeSource() {
	setParent(InterfaceMgr::getTopOrPendingLayer());
}

void Timer::releaseLock() {
	if (_lockCount-- == 1 && _deleteRequested)
		destroy();
}

void Timer::serializeFieldsCallback(Timer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Timer::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const uint32 defaultZeroUnsigned = 0;
	const int32 defaultZeroInt = 0;

	Persist::persistBool(persist, "mRunning", &_running);
	Persist::persistValue(persist, "mUseTime", &_useTime);
	Persist::persistBool(persist, "mAutoRestart", &_autoRestart, &defaultFalse);
	Persist::persistValue(persist, "mPeriod", &_period, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mNextUpdate", &_nextUpdate, &defaultZeroUnsigned);
	_notify.persistWithoutAutoSend(persist, "mNotify");
	Persist::persistValue(persist, "mLockCount", &_lockCount, &defaultZeroInt);
	Persist::persistBool(persist, "mDeleteRequested", &_deleteRequested, &defaultFalse);
	persist->persistInstanceReference("mParent", (void **)&_parent, ClassInfo::findByName("ParentControl"));
	Persist::persistBool(persist, "mRegistered", &_registered, &defaultFalse);
}

GenericTimer::GenericTimer(bool fromBackgroundSheep) : Timer() {
	ClassInfo::registerObject("GenericTimer", this);

	_fromBackgroundSheep = fromBackgroundSheep;
}

GenericTimer::GenericTimer(int dynamicCtor) : Timer(dynamicCtor) {
	ClassInfo::registerObject("GenericTimer", this);

	_fromBackgroundSheep = false;
}

GenericTimer::~GenericTimer() {
	ClassInfo::unregisterObject("GenericTimer", this);
}

GenericTimer *GenericTimer::createInstance() {
	return new GenericTimer(0);
}

ClassInfo *GenericTimer::initClassInfo() {
	static const char *const parents[] = {"Timer"};

	return new ClassInfo("GenericTimer", 1, 56, 500, reinterpret_cast<CreateInstanceFunction>(&GenericTimer::createInstance), reinterpret_cast<PersistCallbackFunction>(&GenericTimer::serializeFieldsCallback), nullptr, 1, parents);
}

void *GenericTimer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GenericTimer", kInstanceKindHeap);
}

void GenericTimer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

void GenericTimer::serializeFieldsCallback(GenericTimer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GenericTimer::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistBool(persist, "mFromBackgroundSheep", &_fromBackgroundSheep, &defaultFalse);
}

void GenericTimer::setNextUpdateIfFromBackgroundSheep(uint32 nextUpdate) {
	if (_fromBackgroundSheep)
		_nextUpdate = nextUpdate;
}

GenericTimerArray::GenericTimerArray(int32 growStep) : PtrArray(growStep) {
}

GenericTimerArray::~GenericTimerArray() {
	if (getOwnsItems())
		deleteAll();
}

void GenericTimerArray::deleteItem(void *item) {
	if (item)
		delete static_cast<GenericTimer *>(item);
}

LocalTimer::LocalTimer() : Timer() {
	ClassInfo::registerObject("LocalTimer", this);
}

LocalTimer::LocalTimer(int dynamicCtor) : Timer(dynamicCtor) {
	ClassInfo::registerObject("LocalTimer", this);
}

LocalTimer::~LocalTimer() {
	ClassInfo::unregisterObject("LocalTimer", this);
}

LocalTimer *LocalTimer::createInstance() {
	return new LocalTimer(0);
}

ClassInfo *LocalTimer::initClassInfo() {
	static const char *const parents[] = {"Timer"};

	return new ClassInfo("LocalTimer", 2, 60, 500, reinterpret_cast<CreateInstanceFunction>(&LocalTimer::createInstance), reinterpret_cast<PersistCallbackFunction>(&LocalTimer::serializeFieldsCallback), nullptr, 1, parents);
}

void *LocalTimer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "LocalTimer", kInstanceKindHeap);
}

void LocalTimer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

void LocalTimer::serializeFieldsCallback(LocalTimer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LocalTimer::serializeFields(Persist *persist, int version) {
	_localNotify.persistWithoutAutoSend(persist, "mLocalNotify");
}

void LocalTimer::onExpired(uint32 nextUpdate, uint32 now) {
	if (_localNotify.isValid())
		Notify::send(&_localNotify);
}

} // End of namespace Gk3

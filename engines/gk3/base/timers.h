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

#ifndef GK3_BASE_TIMERS_H
#define GK3_BASE_TIMERS_H

#include "common/hashmap.h"
#include "common/scummsys.h"

#include "gk3/base/notify_targets.h"
#include "gk3/base/ptr_containers.h"

namespace Gk3 {

class ClassInfo;
class ParentControl;
class Persist;

class Callback {
public:
	Callback();
	virtual ~Callback();

	virtual void execute() = 0;
	virtual bool isReady();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Callback *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);
};

class CallbackMgr : public GNotifyTarget {
public:
	CallbackMgr();
	explicit CallbackMgr(int dynamicCtor);
	~CallbackMgr() override;

	void onNotifyTarget(int code) override;

	int addCallback(Callback *callback);

	static void *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Common::HashMap<int, Callback *> _callbacks;
	int _nextCode;
};

class GenericTimerArray : public PtrArray {
public:
	explicit GenericTimerArray(int32 growStep);
	~GenericTimerArray() override;

	void deleteItem(void *item) override;
};

class Timer : public BroadcastTarget {
public:
	Timer();
	explicit Timer(int dynamicCtor);
	~Timer() override;

	void update(uint32 now) override;
	virtual void onExpired(uint32 nextUpdate, uint32 now);

	void destroy();
	void start();
	void stop();
	void restart();
	void setParent(ParentControl *parent);
	void setParentToDefaultTimeSource();

	bool isRunning() const { return _running; }
	uint32 getPeriod() const { return _period; }
	uint32 getNextUpdate() const { return _nextUpdate; }
	Notify *getNotify() { return &_notify; }
	void setUseTime(int useTime) { _useTime = useTime; }
	void setAutoRestart(bool autoRestart) { _autoRestart = autoRestart; }
	void setPeriod(uint32 period) { _period = period; }
	void setNextUpdate(uint32 nextUpdate) { _nextUpdate = nextUpdate; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Timer *object, Persist *persist, int version);
	static Timer *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	bool _running;
	int _useTime;
	bool _autoRestart;
	uint32 _period;
	uint32 _nextUpdate;
	Notify _notify;
	int _lockCount;
	bool _deleteRequested;
	ParentControl *_parent;
	bool _registered;

private:
	void releaseLock();
};

class GenericTimer : public Timer {
public:
	explicit GenericTimer(bool fromBackgroundSheep);
	explicit GenericTimer(int dynamicCtor);
	~GenericTimer() override;

	void setNextUpdateIfFromBackgroundSheep(uint32 nextUpdate);
	void setFromBackgroundSheep(bool fromBackgroundSheep) { _fromBackgroundSheep = fromBackgroundSheep; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GenericTimer *object, Persist *persist, int version);
	static GenericTimer *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	bool _fromBackgroundSheep;
};

class LocalTimer : public Timer {
public:
	LocalTimer();
	explicit LocalTimer(int dynamicCtor);
	~LocalTimer() override;

	void onExpired(uint32 nextUpdate, uint32 now) override;

	Notify *getLocalNotify() { return &_localNotify; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LocalTimer *object, Persist *persist, int version);
	static LocalTimer *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Notify _localNotify;
};

} // End of namespace Gk3

#endif // GK3_BASE_TIMERS_H

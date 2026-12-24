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

#ifndef GK3_GAME_GENERIC_FSM_H
#define GK3_GAME_GENERIC_FSM_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class ClassInfo;
class GenericWaiterAction;
class Notify;
class Persist;

class GenericFSM : public GNotifyTarget {
public:
	explicit GenericFSM(int dynamicCtor);
	~GenericFSM() override;

	void onNotifyTarget(int code) override;
	virtual void executeState(int state, int code) = 0;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GenericFSM *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();

protected:
	int32 _state = 0;
	int32 _numStates = 0;
	Notify _extNotify;
};

class GenericAction {
public:
	GenericAction();
	virtual ~GenericAction();

	virtual void execute(int code) = 0;
	virtual void executeDefault();

	static ClassInfo *initClassInfo();
};

class GenericActionFSM : public GenericFSM {
public:
	explicit GenericActionFSM(int dynamicCtor);
	~GenericActionFSM() override;

	void executeState(int state, int code) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GenericActionFSM *object, Persist *persist, int version);
	static GenericActionFSM *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	bool persistActions(Persist *persist, const char *name, int32 kind);

	Common::Array<RefPtr<GenericAction> > _actions;
};

class GenericWaiter : public BroadcastTarget, public GNotifyTarget {
public:
	GenericWaiter();
	explicit GenericWaiter(int dynamicCtor);
	~GenericWaiter() override;

	void update(uint32 now) override;
	void onNotifyTarget(int code) override;

	void wait(GenericWaiterAction *action);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GenericWaiter *object, Persist *persist, int version);
	static GenericWaiter *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	bool tryExecute();

	uint32 _state = 0;
	GenericWaiterAction *_action;
};

class GenericWaiterAction {
public:
	GenericWaiterAction();
	explicit GenericWaiterAction(int dynamicCtor);
	virtual ~GenericWaiterAction();

	virtual void execute(const Notify *notify) = 0;

	static ClassInfo *initClassInfo();
};

class GenericActionWaiter : public GenericWaiterAction, public GNotifyTarget {
public:
	explicit GenericActionWaiter(int dynamicCtor);
	~GenericActionWaiter() override;

	void execute(const Notify *notify) override;
	void onNotifyTarget(int code) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GenericActionWaiter *object, Persist *persist, int version);
	static GenericActionWaiter *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Notify _notify;
	Notify _waitNotify;
	Common::String _sheepCommand;
};

class GenericWarper : public GenericWaiterAction, public GNotifyTarget {
public:
	GenericWarper(int location, int timeBlock, bool force, const Notify *notify);
	explicit GenericWarper(int dynamicCtor);
	~GenericWarper() override;

	void execute(const Notify *notify) override;
	void onNotifyTarget(int code) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GenericWarper *object, Persist *persist, int version);
	static GenericWarper *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	int _location = 0;
	int _timeBlock = 0;
	bool _force = false;
	Notify _notify;
	Notify _waitNotify;
};

} // End of namespace Gk3

#endif // GK3_GAME_GENERIC_FSM_H

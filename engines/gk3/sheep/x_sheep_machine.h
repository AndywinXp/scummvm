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

#ifndef GK3_SHEEP_X_SHEEP_MACHINE_H
#define GK3_SHEEP_X_SHEEP_MACHINE_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/notify_targets.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

class ClassInfo;
class Notify;
class ParentControl;
class ReportScope;
class SObject;
class XSheepEngine;

struct MachineWait {
	int handle = 0;
	bool done = false;
};

class XSheepMachine : public BroadcastTarget {
public:
	enum State {
		kStateInactive = 0,
		kStateRunning = 1,
		kStatePaused = 2,
		kStateInvalid = 3
	};

	enum RunResult {
		kResultBlocked = 1,
		kResultDone = 2,
		kResultPaused = 3,
		kResultError = 4,
		kResultTerminated = 5
	};

	XSheepMachine();
	~XSheepMachine() override;

	void update(uint32 now) override;

	int run();
	void terminate();
	int32 getWaitCount() const;
	void start(SObject *sheep, int functionIndex, const Notify *notify, ParentControl *owner);
	void setOwner(ParentControl *owner);
	const char *getSheepName() const;
	const char *getFunctionName() const;
	int getLine(int delta) const;
	int interpret();
	void callSysFunction(bool hasResult);
	void attach(ParentControl *owner);
	void detach();
	void postFinishedNotify();
	int addWait();
	bool updateBlocking();

	void dump(const ReportScope *parent) const;
	void dumpSummary(const ReportScope *parent) const;

	static void reportError(const char *text);
	static void reportDivideByZero();
	static void reportInternalFatal();
	static const char *getOpcodeName(int opcode);
	static int getOpcodeOperandCount(int opcode);

	void setEngine(XSheepEngine *engine) { _engine = engine; }
	void setWaitDone(int index);

	int getState() const { return _state; }
	void setState(int state) { _state = state; }
	SObject *getSheep() const { return _sheep; }
	ParentControl *getOwner() const { return _owner; }
	uint16 getMagic() const { return _magic; }
	SheepCodeCursor *getCursor() { return &_cursor; }
	void setPreloadOnly(bool preloadOnly) { _preloadOnly = preloadOnly; }

	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	bool fetchOperand(int32 *operand);
	bool branchTo(int32 target);
	int finishInterpret(int result);

	XSheepEngine *_engine;
	ParentControl *_owner;
	SObject *_sheep;
	SheepCodeCursor _cursor;
	SheepStack _stack;
	Common::Array<MachineWait> _waits;
	bool _preloadOnly;
	bool _blocking;
	bool _waitBlockOpen;
	int _state;
	int _notifyTarget;
	int _notifyCode;
	bool _executing;
	uint16 _magic;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_X_SHEEP_MACHINE_H

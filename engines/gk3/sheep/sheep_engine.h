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

#ifndef GK3_SHEEP_SHEEP_ENGINE_H
#define GK3_SHEEP_SHEEP_ENGINE_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/timers.h"
#include "gk3/graphics/blinkers.h"

namespace Gk3 {

class ClassInfo;
class Layer;
class Notify;
class ParentControl;
class Persist;
class ReportScope;
class SObject;
class SysExports;
class XSheepEngine;
class XSheepMachine;
struct SysExport;

class BackgroundSheep {
public:
	BackgroundSheep();
	BackgroundSheep(const Common::String &sheepName, const Common::String &functionName, Layer *layer);

	bool persist(Persist *archive, const char *name);

	const Common::String &getSheepName() const { return _sheepName; }
	const Common::String &getFunctionName() const { return _functionName; }
	Layer *getLayer() const { return _layer; }

private:
	Common::String _sheepName;
	Common::String _functionName;
	Layer *_layer;
};

class NotifyLink {
public:
	NotifyLink();
	explicit NotifyLink(uint16 magic);
	NotifyLink(uint16 magic, XSheepMachine *machine, int signalIndex);

	void signal();
	bool persist(Persist *persist, const char *name);
	void dump(const ReportScope *parent) const;

	uint16 getMagic() const { return _magic; }
	bool isUsed() const { return _isUsed; }
	void setUsed(bool used) { _isUsed = used; }
	XSheepMachine *getMachine() const { return _machine; }
	void setMachine(XSheepMachine *machine) { _machine = machine; }
	int getSignalIndex() const { return _signalIndex; }
	void setSignalIndex(int signalIndex) { _signalIndex = signalIndex; }

	static uint16 takeNextMagic();

private:
	uint16 _magic;
	bool _isUsed;
	XSheepMachine *_machine;
	int _signalIndex;
};

class SpriteBlinker : public Blinker {
public:
	SpriteBlinker(const char *spriteNameOn, const char *spriteNameOff, const Point &position, int32 period);
	~SpriteBlinker() override;

	void draw(bool state) override;

	void setSpriteName(const char *name);
	void loadSprites();

private:
	Common::String _spriteNameOn;
	Common::String _spriteNameOff;
	int _spriteOn;
	int _spriteOff;
	int _offscreenSprite;
	Point _position;
	Point _endPosition;
};

class SheepBlinker : public SpriteBlinker {
public:
	SheepBlinker();

	virtual void setPreloading(bool preloading);
};

class SheepCodeCursor {
public:
	SheepCodeCursor();

	int32 setFunction(SObject *sheep, int functionIndex);
	void setCode(const byte *functionStart, int32 length);
	bool hasCode() const;
	void clear();
	bool isValid() const;
	void disassemble(Common::String *out, uint32 indent);

	const byte *getBase() const { return _base; }
	const byte *getFunctionStart() const { return _funcStart; }
	const byte *getIp() const { return _ip; }
	int32 getCodeSize() const { return _size; }
	int32 getFunctionLength() const { return _funcLength; }
	XSheepMachine *getMachine() const { return _machine; }
	SObject *getSheep() const { return _sheep; }
	void setMachine(XSheepMachine *machine) { _machine = machine; }

private:
	friend class XSheepMachine;

	const byte *_base;
	int32 _size;
	const byte *_funcStart;
	int32 _funcLength;
	const byte *_ip;
	XSheepMachine *_machine;
	SObject *_sheep;
};

class SheepDumpCallback : public Callback {
public:
	explicit SheepDumpCallback(int dumpKind) : _dumpKind(dumpKind) {}

	void execute() override;

private:
	int _dumpKind;
};

class SheepEngine {
public:
	SheepEngine();
	explicit SheepEngine(int dynamicCtor);
	virtual ~SheepEngine();

	void restartBackgroundSheep();
	void dumpState(const ReportScope *parent);
	void dumpSheep(const ReportScope *parent);
	void dumpThreads(const ReportScope *parent);
	void dumpCommandsMatching(const char *text, const ReportScope *parent);
	void dumpCommandsMatchingAny(const char *text, const ReportScope *parent);
	void dumpCommands(const ReportScope *parent);
	void dumpCommandHelp(const char *name, const ReportScope *parent);
	void setCachingEnabled(bool enable);
	int loadSheep(const char *name, bool quiet, bool *failedToOpen);
	int compileSheep(const char *name, const char *source, int32 length);
	void unloadSheep(uint16 id);
	void addSheepReference(uint16 id);
	void removeSheepReference(uint16 id);
	bool isSheepLoaded(const char *name);
	int findSheepByName(const char *name);
	bool hasFunction(uint16 id, const char *name);
	int32 getFunctionCount(uint16 id);
	const char *getFunctionName(uint16 id, int index);
	bool preloadFunction(int id, const char *functionName);
	void forceUnloadSheep(int id);
	void unloadAllSheep();
	void unloadSheepFiltered(const Common::Array<ParentControl *> *killList, const Common::Array<ParentControl *> *keepList);
	bool usesWaitFunctions(uint16 id, bool warn);
	int startFunction(int id, const char *functionName, const Notify *notify, ParentControl *owner);
	int startFunctionByName(const char *name, const char *functionName, const Notify *notify, ParentControl *owner);
	int runFunction(int id, const char *functionName, const Notify *notify, ParentControl *owner);
	int runFunctionByName(const char *name, const char *functionName, const Notify *notify, ParentControl *owner);
	void killThread(uint16 id);
	void killThreadsOfSheep(uint16 id);
	void suspendThread(uint16 id);
	void resumeThread(uint16 id);
	void setPrintErrors(bool enable);
	bool getPrintErrors();
	int compileCommand(const char *name, const char *command);
	bool runCommand(const char *name, const char *command, const Notify *notify, ParentControl *owner);
	bool runCommandOnce(const char *name, const char *command);
	bool evalInt(const char *expression, int *result);
	bool checkCommandSyntax(const char *command);
	SObject *getSheep(uint16 id);
	XSheepMachine *getThread(uint16 id);
	SysExports *getSysExports();

	void serializeFields(Persist *archive, int version);
	static void serializeFieldsCallback(SheepEngine *object, Persist *archive, int version);
	static void serializeStatics(Persist *archive);
	static SheepEngine *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	static Common::String wrapCommandAsSheep(const char *command);

	XSheepEngine *getEngine() const { return _engine; }

private:
	bool persistBackgroundSheep(Persist *archive, const char *name, int32 kind);

	XSheepEngine *_engine;
	Common::Array<BackgroundSheep> _backgroundSheep;
};

enum SheepOpcode {
	kSheepOpSitnSpin = 0,
	kSheepOpYield = 1,
	kSheepOpCallSysFunctionV = 2,
	kSheepOpCallSysFunctionI = 3,
	kSheepOpCallSysFunctionF = 4,
	kSheepOpCallSysFunctionS = 5,
	kSheepOpBranch = 6,
	kSheepOpBranchGoto = 7,
	kSheepOpBranchIfZero = 8,
	kSheepOpBeginWait = 9,
	kSheepOpEndWait = 10,
	kSheepOpReturnV = 11,
	kSheepOpFatal = 12,
	kSheepOpStoreI = 13,
	kSheepOpStoreF = 14,
	kSheepOpStoreS = 15,
	kSheepOpLoadI = 16,
	kSheepOpLoadF = 17,
	kSheepOpLoadS = 18,
	kSheepOpPushI = 19,
	kSheepOpPushF = 20,
	kSheepOpPushS = 21,
	kSheepOpPop = 22,
	kSheepOpAddI = 23,
	kSheepOpAddF = 24,
	kSheepOpSubtractI = 25,
	kSheepOpSubtractF = 26,
	kSheepOpMultiplyI = 27,
	kSheepOpMultiplyF = 28,
	kSheepOpDivideI = 29,
	kSheepOpDivideF = 30,
	kSheepOpNegateI = 31,
	kSheepOpNegateF = 32,
	kSheepOpIsEqualI = 33,
	kSheepOpIsEqualF = 34,
	kSheepOpIsNotEqualI = 35,
	kSheepOpIsNotEqualF = 36,
	kSheepOpIsGreaterI = 37,
	kSheepOpIsGreaterF = 38,
	kSheepOpIsLessI = 39,
	kSheepOpIsLessF = 40,
	kSheepOpIsGreaterEqualI = 41,
	kSheepOpIsGreaterEqualF = 42,
	kSheepOpIsLessEqualI = 43,
	kSheepOpIsLessEqualF = 44,
	kSheepOpIToF = 45,
	kSheepOpFToI = 46,
	kSheepOpModulo = 47,
	kSheepOpAnd = 48,
	kSheepOpOr = 49,
	kSheepOpNot = 50,
	kSheepOpGetString = 51,
	kSheepOpDebugBreakpoint = 52
};

struct SheepValue {
	union {
		int32 intValue;
		float floatValue;
		const char *stringValue;
		int64 slotValue;
	};
};

struct SheepCall {
	bool preload = false;
	const Notify *wait = nullptr;
	SheepCodeCursor *thread = nullptr;
	SheepValue *result = nullptr;
	const SheepValue *args = nullptr;
	int32 argCount = 0;
	const SysExport *command = nullptr;
};

typedef int (*SheepCommandFunction)(SheepCall *call);

class SheepStack {
public:
	explicit SheepStack(int32 count);

	void push(SheepValue value);
	SheepValue pop();
	void drop();
	void popCount(int32 count);

	SheepValue *getAt(int32 depth);
	SheepValue *getTop() { return getAt(0); }
	int32 getTopIndex() const { return _top; }
	int32 getSize() const { return (int32)_values.size(); }
	void reset() { _top = -1; }

	void logPush(int32 value) const;
	void logDrop() const;
	void logPopCount(int32 count) const;
	void logPop() const;

private:
	Common::Array<SheepValue> _values;
	int32 _top;
	SheepValue _guardSlot;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_SHEEP_ENGINE_H

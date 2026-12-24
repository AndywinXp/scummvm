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

#ifndef GK3_SHEEP_X_SHEEP_ENGINE_H
#define GK3_SHEEP_X_SHEEP_ENGINE_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/notify_targets.h"
#include "gk3/base/ptr_containers.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sheep/z_reporter.h"

namespace Gk3 {

class ClassInfo;
class Notify;
class ParentControl;
class Persist;
class ReportScope;
class SObject;
class SheepBlinker;
class SysExports;
class XSheepMachine;

class SObjectArray : public PtrArray {
public:
	SObjectArray() : PtrArray(20) {}
	~SObjectArray() override;

	void deleteItem(void *item) override;
};

class XSheepMachineArray : public PtrArray {
public:
	XSheepMachineArray() : PtrArray(20) {}
	~XSheepMachineArray() override;

	void deleteItem(void *item) override;
};

class XSheepEngine : public GNotifyTarget {
public:
	XSheepEngine(int compileMode, int functionSet);
	explicit XSheepEngine(int dynamicCtor);
	~XSheepEngine() override;

	void onNotifyTarget(int code) override;

	NotifyLink *getNotifyLink(int handle);
	int addNotifyLink(XSheepMachine *machine, int signalIndex);

	void killAllThreads();
	int loadSheep(const char *name, bool quiet, bool *wasMissing);
	int compileSheep(const char *name, const char *buffer, int32 length);
	void unloadSheep(uint16 id);
	bool hasFunction(uint16 id, const char *name);
	int32 getFunctionCount(uint16 id);
	const char *getFunctionName(uint16 id, int index);
	bool checkSyntax(const char *buffer, int32 length);
	void forceUnloadSheep(int index);
	void unloadSheepFiltered(const Common::Array<ParentControl *> *killList, const Common::Array<ParentControl *> *keepList);
	int getSheepHandle(uint32 index);
	void killThread(uint16 id);
	void killThreadsOfSheep(uint16 index);
	int getThreadHandle(uint32 index);
	void suspendThread(uint16 id);
	void resumeThread(uint16 id);
	void getActiveThreadHandles(Common::Array<uint32> *handles);
	int findSheepByName(const char *name);
	int findThreadOfFunction(uint16 id, int functionIndex);
	int acquireSheepSlot(SObject **slot);
	int acquireThreadSlot(XSheepMachine **slot);
	SObject *getLoadedSheep(int index, const char *name);
	int startThread(int id, const char *functionName, const Notify *notify, ParentControl *owner, int mode);
	void addSheepReference(uint16 id);

	void dumpState(const ReportScope *parent);
	void dumpSheep(const ReportScope *parent);
	void dumpThreads(const ReportScope *parent);
	void dumpCommandsMatching(const char *text, const ReportScope *parent);
	void dumpCommandsMatchingAny(const char *text, const ReportScope *parent);
	void dumpCommands(const ReportScope *parent);
	void dumpCommandHelp(const char *name, const ReportScope *parent);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(XSheepEngine *object, Persist *persist, int version);
	static XSheepEngine *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	static bool isValidCompileMode(int mode);
	static bool isValidFunctionSet(int functionSet);
	static bool isDebugFlagSet(int flag);
	static bool isDeveloperMode();

	SObject *getSheepAt(int32 index);
	XSheepMachine *getThreadAt(int32 index);
	SysExports *getSysExports() const { return _sysExports; }
	ZReporter *getReporter() const { return _reporter; }
	bool isCachingDisabled() const { return _disableCaching; }
	void setCachingDisabled(bool disabled) { _disableCaching = disabled; }
	int getCompileMode() const { return _compileMode; }
	int getFunctionSet() const { return _functionSet; }
	SheepBlinker *getBlinker() const { return _blinker; }

private:
	void initMembers();
	bool persistNotifies(Persist *persist, const char *name, int32 kind);

	int _compileMode;
	int _functionSet;
	SObjectArray _objectCode;
	ZBasicReporter _basicReporter;
	ZReporter *_userReporter;
	ZReporter *_reporter;
	Common::Array<NotifyLink> _notifies;
	XSheepMachineArray _threads;
	SysExports *_sysExports;
	SheepBlinker *_blinker;
	bool _disableCaching;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_X_SHEEP_ENGINE_H

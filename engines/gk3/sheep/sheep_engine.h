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

#include "gk3/sheep/background_sheep.h"

namespace Gk3 {

class ClassInfo;
class Notify;
class ParentControl;
class Persist;
class ReportScope;
class SObject;
class SysExports;
class XSheepEngine;
class XSheepMachine;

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

	static Common::String wrapCommandAsSheep(const char *command);

	XSheepEngine *getEngine() const { return _engine; }

private:
	bool persistBackgroundSheep(Persist *archive, const char *name, int32 kind);

	XSheepEngine *_engine;
	Common::Array<BackgroundSheep> _backgroundSheep;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_SHEEP_ENGINE_H

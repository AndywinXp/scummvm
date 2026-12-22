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
#include "gk3/base/notify.h"
#include "gk3/interface/layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/sheep/s_object.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sheep/sys_exports.h"
#include "gk3/sheep/x_sheep_engine.h"
#include "gk3/sheep/x_sheep_machine.h"

namespace Gk3 {

SheepEngine::SheepEngine() {
	int compileMode = 2;

	if (Gk3Engine::getExecutableMode() == kExecutableModeRelease)
		compileMode = 0;

	_engine = new XSheepEngine(compileMode, 2);
}

SheepEngine::SheepEngine(int dynamicCtor) : _engine(nullptr) {
}

SheepEngine::~SheepEngine() {
	delete _engine;
	_engine = nullptr;
}

SheepEngine *SheepEngine::createInstance() {
	return new SheepEngine(0);
}

void SheepEngine::serializeFieldsCallback(SheepEngine *object, Persist *archive, int version) {
	object->serializeFields(archive, version);
}

void SheepEngine::serializeStatics(Persist *archive) {
	const int32 defaultZeroInt = 0;
	int &commandCounter = g_engine->getSheepCommandCounter();
	int32 counter = commandCounter;

	Persist::persistValue(archive, "counter", &counter, &defaultZeroInt);

	if (!archive->isSaving()) {
		if (commandCounter < counter)
			commandCounter = counter;
	}
}

bool SheepEngine::persistBackgroundSheep(Persist *archive, const char *name, int32 kind) {
	PersistScope scope(archive, name, kind);
	int32 count = (int32)_backgroundSheep.size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(archive, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("SheepEngine::persistBackgroundSheep(): negative count %d", count);
		count = 0;
	}

	_backgroundSheep.resize(count, BackgroundSheep());

	for (int32 i = 0; i < count; i++) {
		Common::String key = scope.getName() + Gk3Engine::toString(i);
		if (!_backgroundSheep[i].persist(archive, key.c_str()))
			result = false;
	}

	return result;
}

void SheepEngine::serializeFields(Persist *archive, int version) {
	archive->persistInstanceReference("mEngine", (void **)&_engine, ClassInfo::findByName("XSheepEngine"));

	if (archive->isSaving()) {
		Common::Array<uint32> handles;

		_engine->getActiveThreadHandles(&handles);
		_backgroundSheep.clear();

		for (uint32 i = 0; i < handles.size(); i++) {
			XSheepMachine *thread = getThread((uint16)handles[i]);
			const char *threadFunction = thread->getFunctionName();
			if (!threadFunction) {
				warning("SheepEngine::serializeFields(): a running thread has a function without a name");
				threadFunction = "";
			}

			Common::String functionName(threadFunction);

			if (functionName.contains("_Background$"))
				_backgroundSheep.push_back(BackgroundSheep(thread->getSheepName(), functionName, static_cast<Layer *>(thread->getOwner())));
		}
	}

	persistBackgroundSheep(archive, "mBackgroundSheep", 1);
}

void SheepEngine::restartBackgroundSheep() {
	for (uint32 i = 0; i < _backgroundSheep.size(); i++)
		startFunctionByName(_backgroundSheep[i].getSheepName().c_str(), _backgroundSheep[i].getFunctionName().c_str(), nullptr, _backgroundSheep[i].getLayer());

	_backgroundSheep.clear();
}

void SheepEngine::setCachingEnabled(bool enable) {
	_engine->setCachingDisabled(!enable);
}

int SheepEngine::loadSheep(const char *name, bool quiet, bool *failedToOpen) {
	return _engine->loadSheep(name, quiet, failedToOpen);
}

int SheepEngine::compileSheep(const char *name, const char *source, int32 length) {
	return _engine->compileSheep(name, source, length);
}

void SheepEngine::unloadSheep(uint16 id) {
	_engine->unloadSheep(id);
}

void SheepEngine::addSheepReference(uint16 id) {
	_engine->addSheepReference(id);
}

void SheepEngine::removeSheepReference(uint16 id) {
	SObject *sheep = _engine->getSheepAt(id);
	if (!sheep)
		return;

	sheep->setRefCount(sheep->getRefCount() - 1);
}

bool SheepEngine::isSheepLoaded(const char *name) {
	return _engine->findSheepByName(name) != -1;
}

int SheepEngine::findSheepByName(const char *name) {
	return _engine->findSheepByName(name);
}

bool SheepEngine::hasFunction(uint16 id, const char *name) {
	return _engine->hasFunction(id, name);
}

int32 SheepEngine::getFunctionCount(uint16 id) {
	return _engine->getFunctionCount(id);
}

const char *SheepEngine::getFunctionName(uint16 id, int index) {
	return _engine->getFunctionName(id, index);
}

bool SheepEngine::preloadFunction(int id, const char *functionName) {
	return _engine->startThread(id, functionName, nullptr, nullptr, 2) != -1;
}

void SheepEngine::forceUnloadSheep(int id) {
	_engine->forceUnloadSheep(id);
}

void SheepEngine::unloadAllSheep() {
	_engine->unloadSheepFiltered(nullptr, nullptr);
}

void SheepEngine::unloadSheepFiltered(const Common::Array<ParentControl *> *killList, const Common::Array<ParentControl *> *keepList) {
	_engine->unloadSheepFiltered(killList, keepList);
}

bool SheepEngine::usesWaitFunctions(uint16 id, bool warn) {
	SObject *sheep = getSheep(id);
	if (!sheep)
		return false;

	int32 importCount = sheep->getImportCount();
	for (int32 i = 0; i < importCount; i++) {
		const SysExport *record = sheep->getImport(i);
		if (!record)
			continue;

		if (record->flags == 1 || record->flags == 3) {
			if (warn)
				warning("Attempt to use illegal \"wait\" function '%s'.", record->name);

			return true;
		}
	}

	return false;
}

int SheepEngine::startFunction(int id, const char *functionName, const Notify *notify, ParentControl *owner) {
	return _engine->startThread(id, functionName, notify, owner, 0);
}

int SheepEngine::startFunctionByName(const char *name, const char *functionName, const Notify *notify, ParentControl *owner) {
	int id = loadSheep(name, false, nullptr);
	return startFunction(id, functionName, notify, owner);
}

int SheepEngine::runFunction(int id, const char *functionName, const Notify *notify, ParentControl *owner) {
	return _engine->startThread(id, functionName, notify, owner, 1);
}

int SheepEngine::runFunctionByName(const char *name, const char *functionName, const Notify *notify, ParentControl *owner) {
	int id = loadSheep(name, false, nullptr);
	return runFunction(id, functionName, notify, owner);
}

void SheepEngine::killThread(uint16 id) {
	_engine->killThread(id);
}

void SheepEngine::killThreadsOfSheep(uint16 id) {
	_engine->killThreadsOfSheep(id);
}

void SheepEngine::suspendThread(uint16 id) {
	_engine->suspendThread(id);
}

void SheepEngine::resumeThread(uint16 id) {
	_engine->resumeThread(id);
}

void SheepEngine::setPrintErrors(bool enable) {
	_engine->getReporter()->setPrintInfos(enable);
}

bool SheepEngine::getPrintErrors() {
	return _engine->getReporter()->getPrintInfos();
}

Common::String SheepEngine::wrapCommandAsSheep(const char *command) {
	if (*command == '#')
		return Common::String(command + 1);

	return Common::String("code{X$(){") + command + ";}}";
}

int SheepEngine::compileCommand(const char *name, const char *command) {
	const char *commandName = name;
	if (!commandName || !*commandName)
		commandName = "Unknown";

	int counter = g_engine->getSheepCommandCounter()++;
	Common::String buffer = Common::String::format("`%s`:%d", commandName, counter);
	Common::String source = wrapCommandAsSheep(command);
	return compileSheep(buffer.c_str(), source.c_str(), (int32)source.size());
}

bool SheepEngine::runCommand(const char *name, const char *command, const Notify *notify, ParentControl *owner) {
	int id = compileCommand(name, command);
	if (id == -1) {
		Notify failed(notify ? notify->getTarget() : 0, notify ? notify->getCode() : 0);

		g_engine->postNotify(&failed);
		return false;
	}

	runFunction(id, nullptr, notify, owner);
	return true;
}

bool SheepEngine::runCommandOnce(const char *name, const char *command) {
	int id = compileCommand(name, command);
	if (id == -1)
		return false;

	return preloadFunction(id, nullptr);
}

bool SheepEngine::evalInt(const char *expression, int *result) {
	Common::String source = Common::String::format("symbols{int rc$;}code{eval$(){rc$=%s;}}", expression);
	if (source.size() > 999) {
		warning("SheepEngine::evalInt(): the expression is longer than the 1000 character buffer");
		source = source.substr(0, 999);
	}

	int id = compileSheep("Int Evaluation", source.c_str(), (int32)source.size());
	bool evaluated = false;
	bool developer = XSheepEngine::isDeveloperMode();

	*result = 0;

	if (id == -1)
		return false;

	if (!developer || !usesWaitFunctions((uint16)id, true)) {
		SObject *sheep = getSheep((uint16)id);
		uint16 threadId = (uint16)startFunction(id, nullptr, nullptr, nullptr);
		XSheepMachine *machine = getThread(threadId);
		if (!machine) {
			warning("SheepEngine::evalInt(): no thread for '%s'", expression);
		} else {
			int runResult = machine->run();
			if (runResult == XSheepMachine::kResultDone) {
				evaluated = true;
				*result = sheep->getVariables()[0].intValue;
			} else if (developer) {
				warning("Invalid sheep execution for '%s' - result == %d (must be kDone).", expression, runResult);
				killThread(threadId);
			}
		}
	}

	unloadSheep((uint16)id);
	return evaluated;
}

bool SheepEngine::checkCommandSyntax(const char *command) {
	Common::String source = wrapCommandAsSheep(command);
	return _engine->checkSyntax(source.c_str(), (int32)source.size());
}

SObject *SheepEngine::getSheep(uint16 id) {
	return _engine->getSheepAt(id);
}

XSheepMachine *SheepEngine::getThread(uint16 id) {
	return _engine->getThreadAt(id);
}

SysExports *SheepEngine::getSysExports() {
	return _engine->getSysExports();
}

} // End of namespace Gk3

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

#include "common/debug.h"
#include "common/endian.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/interface/parent_control.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/sheep/s_component.h"
#include "gk3/sheep/s_loader.h"
#include "gk3/sheep/s_object.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/sheep_blinker.h"
#include "gk3/sheep/sys_exports.h"
#include "gk3/sheep/x_sheep_engine.h"
#include "gk3/sheep/x_sheep_machine.h"

namespace Gk3 {

SObjectArray::~SObjectArray() {
	if (getOwnsItems())
		deleteAll();
}

void SObjectArray::deleteItem(void *item) {
	if (item)
		delete static_cast<SObject *>(item);
}

XSheepMachineArray::~XSheepMachineArray() {
	if (getOwnsItems())
		deleteAll();
}

void XSheepMachineArray::deleteItem(void *item) {
	if (item)
		delete static_cast<XSheepMachine *>(item);
}

XSheepEngine::XSheepEngine(int compileMode, int functionSet) : GNotifyTarget(), _compileMode(compileMode), _functionSet(functionSet), _userReporter(nullptr), _reporter(nullptr), _sysExports(nullptr), _blinker(nullptr), _disableCaching(true) {
	ClassInfo::registerObject("XSheepEngine", this);

	if (isDeveloperMode())
		_blinker = new SheepBlinker();

	initMembers();
	_reporter = &_basicReporter;
}

XSheepEngine::XSheepEngine(int dynamicCtor) : GNotifyTarget(dynamicCtor), _compileMode(1), _functionSet(2), _userReporter(nullptr), _reporter(&_basicReporter), _sysExports(nullptr), _blinker(nullptr), _disableCaching(false) {
	ClassInfo::registerObject("XSheepEngine", this);

	if (isDeveloperMode())
		_blinker = new SheepBlinker();

	initMembers();
}

XSheepEngine::~XSheepEngine() {
	ClassInfo::unregisterObject("XSheepEngine", this);

	delete _sysExports;
	_sysExports = nullptr;
	delete _blinker;
	_blinker = nullptr;

	if (_threads.getOwnsItems())
		_threads.deleteAll();

	delete _userReporter;
	_userReporter = nullptr;

	if (_objectCode.getOwnsItems())
		_objectCode.deleteAll();
}

ClassInfo *XSheepEngine::initClassInfo() {
	static const char *const parents[] = {"GNotifyTarget"};

	return new ClassInfo("XSheepEngine", 3, 232, 200, reinterpret_cast<CreateInstanceFunction>(&XSheepEngine::createInstance), reinterpret_cast<PersistCallbackFunction>(&XSheepEngine::serializeFieldsCallback), nullptr, 1, parents);
}

void *XSheepEngine::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "XSheepEngine", kInstanceKindHeap);
}

void XSheepEngine::initMembers() {
	_objectCode.setOwnsItems(true);
	_threads.setOwnsItems(true);
	_sysExports = new SysExports();
}

bool XSheepEngine::isValidCompileMode(int mode) {
	return mode >= 0 && mode <= 2;
}

bool XSheepEngine::isValidFunctionSet(int functionSet) {
	return functionSet >= 0 && functionSet <= 2;
}

bool XSheepEngine::isDebugFlagSet(int flag) {
	return g_engine->getDebugManagerFlag(flag);
}

bool XSheepEngine::isDeveloperMode() {
	return Gk3Engine::getExecutableMode() == kExecutableModeRelease;
}

SObject *XSheepEngine::getSheepAt(int32 index) {
	if (index < 0 || index >= _objectCode.getCount()) {
		warning("XSheepEngine::getSheepAt(): index %d out of range", index);
		return nullptr;
	}

	return static_cast<SObject *>(*_objectCode.elementAt(index));
}

XSheepMachine *XSheepEngine::getThreadAt(int32 index) {
	if (index < 0 || index >= _threads.getCount()) {
		warning("XSheepEngine::getThreadAt(): index %d out of range", index);
		return nullptr;
	}

	return static_cast<XSheepMachine *>(*_threads.elementAt(index));
}

void XSheepEngine::onNotifyTarget(int code) {
	NotifyLink *link = getNotifyLink(code);
	if (link)
		link->signal();
}

NotifyLink *XSheepEngine::getNotifyLink(int handle) {
	uint32 index = (uint16)handle;
	if (index >= _notifies.size())
		return nullptr;

	if (_notifies[index].getMagic() != (uint16)((uint32)handle >> 16))
		return nullptr;

	return &_notifies[index];
}

int XSheepEngine::addNotifyLink(XSheepMachine *machine, int signalIndex) {
	int32 index = -1;

	for (uint32 i = 0; i < _notifies.size(); i++) {
		if (!_notifies[i].isUsed()) {
			index = (int32)i;
			break;
		}
	}

	if (index != -1) {
		_notifies[index].setMachine(machine);
		_notifies[index].setSignalIndex(signalIndex);
		_notifies[index].setUsed(true);
	} else {
		index = (int32)_notifies.size();

		NotifyLink link(NotifyLink::takeNextMagic(), machine, signalIndex);

		_notifies.push_back(link);
	}

	return (uint32)(uint16)index | ((uint32)_notifies[index].getMagic() << 16);
}

void XSheepEngine::killAllThreads() {
	int32 count = _threads.getCount();
	for (int32 i = 0; i < count; i++) {
		XSheepMachine *machine = getThreadAt(i);
		if (machine->getState())
			machine->terminate();
	}
}

int XSheepEngine::loadSheep(const char *name, bool quiet, bool *wasMissing) {
	int result = findSheepByName(name);
	if (result != -1)
		return result;

	Common::String fileName(name);
	bool appendExtension = true;

	// The original compares the last three characters with ".shp", so the extension is always appended.
	if (fileName.size() >= 3)
		appendExtension = scumm_stricmp(fileName.substr(fileName.size() - 3).c_str(), ".shp") != 0;

	if (appendExtension)
		fileName += ".shp";

	FileMgr *fileMgr = g_engine->getFileMgr();
	int handleStorage = 0;
	int handle = *fileMgr->open(&handleStorage, fileName.c_str(), 1);
	byte *buffer = nullptr;

	if (wasMissing)
		*wasMissing = handle == 0;

	if (handle) {
		int32 size = fileMgr->getFileSize(handle);
		if (size > 0) {
			buffer = new byte[size];
			if (fileMgr->read(handle, buffer, size, 1) != 1) {
				delete[] buffer;
				buffer = nullptr;
				warning("Unable to load sheep '%s' - cannot read from file", fileName.c_str());
			}

			fileMgr->close(handle);

			if (buffer)
				result = compileSheep(name, (const char *)buffer, size);
		}
	} else if (!quiet) {
		warning("Unable to load sheep '%s' - cannot open file", fileName.c_str());
	}

	if (handle)
		fileMgr->close(handle);

	delete[] buffer;
	return result;
}

int XSheepEngine::compileSheep(const char *name, const char *buffer, int32 length) {
	uint32 startTime = g_system->getMillis();
	SObject *target = nullptr;
	int handle = acquireSheepSlot(&target);
	CompileSession session(_compileMode, _functionSet);
	int result = -1;

	if (session.loadAndLink(name, (const byte *)buffer, length, target, _sysExports, _reporter)) {
		result = handle;

		if (isDebugFlagSet(31))
			debug("Time to compile sheep '%s' (us): %d", name, (int)((g_system->getMillis() - startTime) * 1000));
	}

	return result;
}

void XSheepEngine::unloadSheep(uint16 id) {
	SObject *sheep = getSheepAt(id);
	if (!sheep)
		return;

	sheep->setUsed(false);
}

bool XSheepEngine::hasFunction(uint16 id, const char *name) {
	SObject *sheep = getSheepAt(id);
	if (!sheep || !sheep->getData())
		return false;

	const SComponent &functions = sheep->getData()->getFunctions();
	if (!functions.isPresent())
		return false;

	if (name && *name)
		return functions.findFunction(name, 0xFFFFFFFF) != -1;

	return functions.getDataCount() > 0;
}

int32 XSheepEngine::getFunctionCount(uint16 id) {
	SObject *sheep = getSheepAt(id);
	if (!sheep || !sheep->getData() || !sheep->getData()->getFunctions().isPresent()) {
		warning("XSheepEngine::getFunctionCount(): the sheep %d has no functions component", id);
		return 0;
	}

	return sheep->getData()->getFunctions().getDataCount();
}

const char *XSheepEngine::getFunctionName(uint16 id, int index) {
	SObject *sheep = getSheepAt(id);
	if (!sheep || !sheep->getData() || !sheep->getData()->getFunctions().isPresent()) {
		warning("XSheepEngine::getFunctionName(): the sheep %d has no functions component", id);
		return nullptr;
	}

	const SComponent &functions = sheep->getData()->getFunctions();
	if (index < 0 || index >= functions.getDataCount()) {
		warning("XSheepEngine::getFunctionName(): function %d out of range", index);
		return nullptr;
	}

	const byte *record = functions.getRecord(index);
	if (READ_LE_UINT16(record) == 0)
		return nullptr;

	return (const char *)(record + 2);
}

bool XSheepEngine::checkSyntax(const char *buffer, int32 length) {
	SObject sheep;
	CompileSession session(2, 2);
	bool printInfos = _reporter->getPrintInfos();

	_reporter->setPrintInfos(false);

	bool result = session.loadAndLink("<syntax check>", (const byte *)buffer, length, &sheep, _sysExports, _reporter);

	_reporter->setPrintInfos(printInfos);
	return result;
}

void XSheepEngine::forceUnloadSheep(int index) {
	killThreadsOfSheep((uint16)index);

	SObject *sheep = getSheepAt((uint16)index);
	if (!sheep)
		return;

	if (sheep->getRefCount() < 0)
		warning("XSheepEngine::forceUnloadSheep(): negative reference count %d", sheep->getRefCount());

	sheep->setRefCount(0);
	unloadSheep((uint16)index);
}

void XSheepEngine::unloadSheepFiltered(const Common::Array<ParentControl *> *killList, const Common::Array<ParentControl *> *keepList) {
	int32 count = _objectCode.getCount();
	for (int32 index = 0; index < count; index++) {
		SObject *sheep = getLoadedSheep(index, nullptr);
		if (!sheep)
			continue;

		if (!killList && !keepList) {
			forceUnloadSheep(getSheepHandle(index));
			continue;
		}

		int32 threadCount = _threads.getCount();
		bool unload = false;

		for (int32 i = 0; i < threadCount && sheep->getRefCount(); i++) {
			XSheepMachine *machine = getThreadAt(i);
			int state = machine->getState();
			SObject *running = (state == 1 || state == 2) ? machine->getSheep() : nullptr;
			if (running != sheep)
				continue;

			ParentControl *owner = machine->getOwner();

			if (killList) {
				for (uint32 k = 0; k < killList->size(); k++) {
					if ((*killList)[k] == owner) {
						unload = true;
						break;
					}
				}
			}

			if (keepList) {
				bool kept = false;

				for (uint32 k = 0; k < keepList->size(); k++) {
					if ((*keepList)[k] == owner) {
						kept = true;
						break;
					}
				}

				if (!kept)
					unload = true;
			}

			if (unload)
				forceUnloadSheep(getSheepHandle(index));

			break;
		}
	}
}

int XSheepEngine::getSheepHandle(uint32 index) {
	SObject *sheep = getSheepAt(index);
	if (!sheep)
		return -1;

	return (uint32)(uint16)index | ((uint32)sheep->getMagic() << 16);
}

void XSheepEngine::killThread(uint16 id) {
	XSheepMachine *machine = getThreadAt(id);
	if (!machine)
		return;

	machine->terminate();
}

void XSheepEngine::killThreadsOfSheep(uint16 index) {
	SObject *sheep = getSheepAt(index);
	if (!sheep)
		return;

	int32 count = _threads.getCount();
	for (int32 i = 0; i < count; i++) {
		if (!sheep->getRefCount())
			break;

		XSheepMachine *machine = getThreadAt(i);
		int state = machine->getState();
		SObject *running = (state == 1 || state == 2) ? machine->getSheep() : nullptr;
		if (running == sheep)
			killThread((uint16)getThreadHandle(i));
	}
}

int XSheepEngine::getThreadHandle(uint32 index) {
	XSheepMachine *machine = getThreadAt(index);
	if (!machine)
		return -1;

	return (uint32)(uint16)index | ((uint32)machine->getMagic() << 16);
}

void XSheepEngine::suspendThread(uint16 id) {
	XSheepMachine *machine = getThreadAt(id);
	if (!machine)
		return;

	machine->setState(XSheepMachine::kStatePaused);
}

void XSheepEngine::resumeThread(uint16 id) {
	XSheepMachine *machine = getThreadAt(id);
	if (!machine)
		return;

	machine->setState(XSheepMachine::kStateRunning);
}

void XSheepEngine::getActiveThreadHandles(Common::Array<uint32> *handles) {
	int32 count = _threads.getCount();
	for (int32 i = 0; i < count; i++) {
		XSheepMachine *machine = static_cast<XSheepMachine *>(*_threads.elementAt(i));
		if (machine && machine->getState())
			handles->push_back((uint32)getThreadHandle(i));
	}
}

int XSheepEngine::findSheepByName(const char *name) {
	int32 count = _objectCode.getCount();
	for (int32 i = 0; i < count; i++) {
		if (getLoadedSheep(i, name))
			return getSheepHandle(i);
	}

	return -1;
}

int XSheepEngine::findThreadOfFunction(uint16 id, int functionIndex) {
	SObject *sheep = getSheepAt(id);
	if (!sheep || !sheep->getData())
		return -1;

	const SComponent &functions = sheep->getData()->getFunctions();
	int32 count = _threads.getCount();
	for (int32 i = 0; i < count; i++) {
		XSheepMachine *machine = static_cast<XSheepMachine *>(*_threads.elementAt(i));
		if (!machine)
			continue;

		int state = machine->getState();
		if (!state)
			continue;

		SObject *running = (state == 1 || state == 2) ? machine->getSheep() : nullptr;
		if (running != sheep)
			continue;

		const char *functionName = machine->getFunctionName();
		if (!functionName) {
			warning("XSheepEngine::findThreadOfFunction(): a running thread has a function without a name");
			functionName = "";
		}

		if (functionIndex == functions.findFunction(functionName, 0xFFFFFFFF))
			return getThreadHandle(i);
	}

	return -1;
}

int XSheepEngine::acquireSheepSlot(SObject **slot) {
	int handle = -1;
	int32 count = _objectCode.getCount();

	*slot = nullptr;

	if (count >= 20) {
		for (int32 i = 0; i < count; i++) {
			SObject *candidate = getSheepAt(i);
			if (!candidate->isUsed() || !candidate->getData() || (!candidate->getRefCount() && candidate->getLastUsedMs() != 0x7FFFFFFF)) {
				*slot = candidate;
				handle = getSheepHandle(i);
				break;
			}
		}
	}

	if (*slot) {
		if ((*slot)->isUsed())
			(*slot)->setUsed(false);

		return handle;
	}

	SObject *created = new SObject();

	*slot = created;

	int32 index = _objectCode.add(created);
	return getSheepHandle(index);
}

int XSheepEngine::acquireThreadSlot(XSheepMachine **slot) {
	int handle = -1;
	int32 count = _threads.getCount();

	*slot = nullptr;

	if (count >= 5) {
		for (int32 i = 0; i < count; i++) {
			XSheepMachine *candidate = getThreadAt(i);
			if (!candidate->getState()) {
				*slot = candidate;
				handle = getThreadHandle(i);
				break;
			}
		}
	}

	if (!*slot) {
		XSheepMachine *created = new XSheepMachine();

		*slot = created;

		int32 index = _threads.add(created);

		handle = getThreadHandle(index);
		created->setEngine(this);
		created->enable();
	}

	return handle;
}

SObject *XSheepEngine::getLoadedSheep(int index, const char *name) {
	SObject *sheep = getSheepAt(index);
	if (!sheep || !sheep->isUsed() || !sheep->getData())
		return nullptr;

	if (name && scumm_stricmp(sheep->getData()->getName().c_str(), name) != 0)
		return nullptr;

	if (isDeveloperMode() && (_disableCaching || sheep->getNoCache()) && !sheep->getRefCount()) {
		sheep->setUsed(false);
		return nullptr;
	}

	return sheep;
}

int XSheepEngine::startThread(int id, const char *functionName, const Notify *notify, ParentControl *owner, int mode) {
	SObject *sheep = getSheepAt((uint16)id);
	int result = -1;

	if (sheep && sheep->getData() && sheep->getData()->getFunctions().isPresent()) {
		const SComponent &functions = sheep->getData()->getFunctions();
		int functionIndex = 0;

		if (functionName && *functionName)
			functionIndex = functions.findFunction(functionName, 0xFFFFFFFF);

		if (functionIndex != -1) {
			XSheepMachine *machine = nullptr;

			switch (mode) {
			case 0:
				result = acquireThreadSlot(&machine);
				machine->start(sheep, functionIndex, notify, owner);
				break;
			case 1:
				result = acquireThreadSlot(&machine);
				machine->start(sheep, functionIndex, notify, owner);
				machine->run();
				break;
			case 2:
				result = findThreadOfFunction((uint16)id, functionIndex);
				if (result != -1)
					return result;

				result = acquireThreadSlot(&machine);
				machine->start(sheep, functionIndex, nullptr, nullptr);
				machine->setPreloadOnly(true);

				if (machine->run() != XSheepMachine::kResultDone)
					result = -1;

				break;
			default:
				break;
			}

			if (result != -1)
				return result;
		}
	}

	if (notify)
		g_engine->postNotify(notify);

	return result;
}

void XSheepEngine::addSheepReference(uint16 id) {
	SObject *sheep = getSheepAt(id);
	if (!sheep)
		return;

	sheep->setRefCount(sheep->getRefCount() + 1);
	sheep->touch();
}

bool XSheepEngine::persistNotifies(Persist *archive, const char *name, int32 kind) {
	PersistScope scope(archive, name, kind);
	int32 count = (int32)_notifies.size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(archive, countKey.c_str(), &count, &count);
	NotifyLink prototype(NotifyLink::takeNextMagic());

	if (count < 0) {
		warning("XSheepEngine::persistNotifies(): negative notify link count %d", count);
		count = 0;
	}

	_notifies.resize(count, prototype);

	for (int32 i = 0; i < count; i++) {
		Common::String key = scope.getName() + Gk3Engine::toString(i);
		if (!_notifies[i].persist(archive, key.c_str()))
			result = false;
	}

	return result;
}

void XSheepEngine::serializeFields(Persist *archive, int version) {
	const int defaultCompileMode = 1;
	const int defaultFunctionSet = 2;
	const bool defaultFalse = false;

	archive->persistCompileMode("mCompileMode", &_compileMode, &defaultCompileMode);
	archive->persistFunctionSet("mFunctionSet", &_functionSet, &defaultFunctionSet);
	archive->comment("member: type=%s, owner type=%s", "ZBasicReporter", "XSheepEngine");
	archive->persistInstanceReference("mUserReporter", (void **)&_userReporter, ClassInfo::findByName("ZReporter"));
	archive->persistInstanceReference("mReporter", (void **)&_reporter, ClassInfo::findByName("ZReporter"));
	persistNotifies(archive, "mNotifies", 1);

	if (isDeveloperMode())
		Persist::persistBool(archive, "mDisableCaching", &_disableCaching, &defaultFalse);
}

void XSheepEngine::serializeFieldsCallback(XSheepEngine *object, Persist *archive, int version) {
	object->serializeFields(archive, version);
}

XSheepEngine *XSheepEngine::createInstance() {
	return new XSheepEngine(0);
}

} // End of namespace Gk3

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
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/base/rect.h"
#include "gk3/dev/report_scope.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/sheep/background_sheep.h"
#include "gk3/sheep/notify_link.h"
#include "gk3/sheep/s_component.h"
#include "gk3/sheep/s_object.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/sheep_blinker.h"
#include "gk3/sheep/sheep_code_cursor.h"
#include "gk3/sheep/sheep_dump_callback.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sheep/sheep_opcode.h"
#include "gk3/sheep/sheep_stack.h"
#include "gk3/sheep/sys_exports.h"
#include "gk3/sheep/x_sheep_engine.h"
#include "gk3/sheep/x_sheep_machine.h"

namespace Gk3 {

SheepEngine::SheepEngine() {
	ClassInfo::registerObject("SheepEngine", this);

	int compileMode = 2;

	if (Gk3Engine::getExecutableMode() == kExecutableModeRelease)
		compileMode = 0;

	_engine = new XSheepEngine(compileMode, 2);
}

SheepEngine::SheepEngine(int dynamicCtor) : _engine(nullptr) {
	ClassInfo::registerObject("SheepEngine", this);
}

SheepEngine::~SheepEngine() {
	ClassInfo::unregisterObject("SheepEngine", this);

	delete _engine;
	_engine = nullptr;
}

ClassInfo *SheepEngine::initClassInfo() {
	return new ClassInfo("SheepEngine", 2, 24, 200, reinterpret_cast<CreateInstanceFunction>(&SheepEngine::createInstance), reinterpret_cast<PersistCallbackFunction>(&SheepEngine::serializeFieldsCallback), reinterpret_cast<PersistStaticsFunction>(&SheepEngine::serializeStatics), 0, nullptr);
}

void *SheepEngine::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SheepEngine", kInstanceKindHeap);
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

BackgroundSheep::BackgroundSheep() : _layer(nullptr) {
}

BackgroundSheep::BackgroundSheep(const Common::String &sheepName, const Common::String &functionName, Layer *layer) : _sheepName(sheepName), _functionName(functionName), _layer(layer) {
}

bool BackgroundSheep::persist(Persist *archive, const char *name) {
	archive->beginObject(name);

	bool result = Persist::persistString(archive, "mSheepName", &_sheepName);

	if (!Persist::persistString(archive, "mFunctionName", &_functionName))
		result = false;

	if (!archive->persistInstanceReference("mLayer", (void **)&_layer, ClassInfo::findByName("Layer")))
		result = false;

	archive->endObject();
	return result;
}

uint16 NotifyLink::takeNextMagic() {
	return g_engine->getNotifyLinkMagicCounter()++;
}

NotifyLink::NotifyLink() : _magic(0), _isUsed(false), _machine(nullptr), _signalIndex(-1) {
}

NotifyLink::NotifyLink(uint16 magic) : _magic(magic), _isUsed(false), _machine(nullptr), _signalIndex(-1) {
}

NotifyLink::NotifyLink(uint16 magic, XSheepMachine *machine, int signalIndex) : _magic(magic), _isUsed(true), _machine(machine), _signalIndex(signalIndex) {
}

void NotifyLink::signal() {
	_isUsed = false;

	if (!_machine)
		return;

	XSheepMachine *machine = _machine;

	_machine = nullptr;
	machine->setWaitDone(_signalIndex);
	machine->updateBlocking();
	machine->run();
}

bool NotifyLink::persist(Persist *archive, const char *name) {
	const uint16 defaultZeroWord = 0;
	const bool defaultFalse = false;

	archive->beginObject(name);

	bool result = Persist::persistValue(archive, "mMagic", &_magic, &defaultZeroWord);

	if (!Persist::persistBool(archive, "mIsUsed", &_isUsed, &defaultFalse))
		result = false;

	archive->endObject();

	if (!archive->isSaving()) {
		_machine = nullptr;
		_signalIndex = -1;

		uint16 &nextMagic = g_engine->getNotifyLinkMagicCounter();

		if (nextMagic <= _magic)
			nextMagic = (uint16)(_magic + 1);
	}

	return result;
}

SheepStack::SheepStack(int32 count) : _top(-1) {
	SheepValue fill;

	fill.slotValue = count;
	_values.resize(count, fill);
	_guardSlot.slotValue = 0;
}

void SheepStack::push(SheepValue value) {
	_top++;

	if (_top == getSize())
		_values.resize(2 * getSize());

	_values[_top] = value;
	logPush(value.intValue);
}

SheepValue SheepStack::pop() {
	logPop();

	if (_top < 0) {
		warning("SheepStack::pop(): the stack is empty");
		_guardSlot.slotValue = 0;
		return _guardSlot;
	}

	return _values[_top--];
}

void SheepStack::drop() {
	logDrop();

	if (_top < 0) {
		warning("SheepStack::drop(): the stack is empty");
		return;
	}

	_top--;
}

void SheepStack::popCount(int32 count) {
	_top -= count;
	logPopCount(count);
}

SheepValue *SheepStack::getAt(int32 depth) {
	int32 index = _top - depth;
	if (depth < 0 || index < 0 || index >= getSize()) {
		warning("SheepStack::getAt(): depth %d is outside the stack (top %d)", depth, _top);
		_guardSlot.slotValue = 0;
		return &_guardSlot;
	}

	return &_values[index];
}

void SheepStack::logPush(int32 value) const {
	if (!XSheepEngine::isDebugFlagSet(30))
		return;

	debug("stack push: 0x%X, top = %d, size = %d", (uint)value, _top, getSize());
}

void SheepStack::logDrop() const {
	if (!XSheepEngine::isDebugFlagSet(30))
		return;

	int32 value = _top >= 0 ? _values[_top].intValue : 0;

	debug("stack pop: 0x%X, top = %d, size = %d", (uint)value, _top - 1, getSize());
}

void SheepStack::logPopCount(int32 count) const {
	if (!XSheepEngine::isDebugFlagSet(30))
		return;

	debug("stack pop %d items: top = %d, size = %d", count, _top, getSize());
}

void SheepStack::logPop() const {
	if (!XSheepEngine::isDebugFlagSet(30))
		return;

	int32 value = _top >= 0 ? _values[_top].intValue : 0;

	debug("stack pop: 0x%X, top = %d, size = %d", (uint)value, _top - 1, getSize());
}

SheepCodeCursor::SheepCodeCursor() : _base(nullptr), _size(0), _funcStart(nullptr), _funcLength(0), _ip(nullptr), _machine(nullptr), _sheep(nullptr) {
}

int32 SheepCodeCursor::setFunction(SObject *sheep, int functionIndex) {
	_sheep = sheep;
	sheep->touch();

	const SObjectData *data = sheep->getData();
	const SComponent &code = data->getCode();
	const SComponent &functions = data->getFunctions();
	if (!code.isPresent() || !functions.isPresent() || functionIndex < 0 || functionIndex >= functions.getDataCount()) {
		warning("SheepCodeCursor::setFunction(): function %d cannot be located", functionIndex);
		clear();
		return 0;
	}

	_base = code.getData() + code.getDataOffset();
	_size = code.getDataSize();
	_ip = _base;

	int32 codeOffset = functions.getFunctionCodeOffset(functionIndex);

	_funcLength = functions.getFunctionLength(functionIndex, code);
	_funcStart = _base + codeOffset;
	_ip = _funcStart;
	return _funcLength;
}

void SheepCodeCursor::setCode(const byte *functionStart, int32 length) {
	_base = functionStart;
	_size = length;
	_funcStart = functionStart;
	_funcLength = length;
	_ip = functionStart;
}

bool SheepCodeCursor::hasCode() const {
	return _machine && _sheep && isValid();
}

void SheepCodeCursor::clear() {
	_base = nullptr;
	_funcStart = nullptr;
	_ip = nullptr;
	_size = 0;
	_funcLength = 0;
	_sheep = nullptr;
}

bool SheepCodeCursor::isValid() const {
	if (!_base)
		return false;

	if (_size < 0)
		return false;

	if (!_funcStart)
		return false;

	if (_funcLength < 0 || _funcStart < _base)
		return false;

	const byte *functionEnd = _funcStart + _funcLength;
	if (functionEnd > _base + _size)
		return false;

	if (!_ip)
		return false;

	return _ip >= _funcStart && _ip <= functionEnd;
}

SpriteBlinker::SpriteBlinker(const char *spriteNameOn, const char *spriteNameOff, const Point &position, int32 period) : Blinker(period), _spriteNameOn(spriteNameOn), _spriteNameOff(spriteNameOff), _spriteOn(0), _spriteOff(0), _offscreenSprite(0), _position(position), _endPosition(position) {
}

SpriteBlinker::~SpriteBlinker() {
	if (g_engine && !g_engine->isInFatalError() && _offscreenSprite) {
		g_engine->releaseSpriteRef(_offscreenSprite);
		g_engine->getSpriteTable()->destroy(g_engine->getSpriteObject(_offscreenSprite));
	}
}

void SpriteBlinker::setSpriteName(const char *name) {
	_spriteNameOn = name;
	_spriteOn = g_engine->getSprite(_spriteNameOn.c_str(), 0, 0);
}

void SpriteBlinker::draw(bool state) {
	if (!_spriteOn || !_spriteOff)
		loadSprites();

	Rect rect(_position.x, _position.y, _endPosition.x, _endPosition.y);

	g_engine->addDirtyRect(&rect);

	int secondarySprite = g_engine->getSecondarySprite();
	Point zeroPoint(0, 0);

	rect = g_engine->clientToScreenRect(&rect);
	g_engine->blitSprite(_offscreenSprite, secondarySprite, &zeroPoint, &rect, nullptr);
	g_engine->blitSprite(_offscreenSprite, state ? _spriteOn : _spriteOff, &zeroPoint, nullptr, nullptr);

	Point destination(rect.left, rect.top);

	g_engine->blitSprite(secondarySprite, _offscreenSprite, &destination, nullptr, nullptr);
}

void SpriteBlinker::loadSprites() {
	_spriteOn = g_engine->getSprite(_spriteNameOn.c_str(), 0, 0);
	_spriteOff = g_engine->getSprite(_spriteNameOff.c_str(), 0, 0);

	const Point *size = g_engine->getSpriteSize(_spriteOn);
	int32 width = size->x;
	int32 height = size->y;

	_endPosition.x = width + _position.x;
	_endPosition.y = height + _position.y;

	Common::String offscreenName = Common::String::format("%s#Offscreen", _spriteNameOn.c_str());

	_offscreenSprite = g_engine->createSprite(offscreenName.c_str(), width, height, 0);
	g_engine->getSpriteObject(_offscreenSprite)->setVisible(false);
}

SheepBlinker::SheepBlinker() : SpriteBlinker("microsheep1", "microsheep2", Point(1, 48), 20) {
}

void SheepBlinker::setPreloading(bool preloading) {
	setSpriteName(preloading ? "microsheep3" : "microsheep1");
}

void NotifyLink::dump(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	if (!_isUsed) {
		scope.print("<not used>\n");
		return;
	}

	if (!_machine) {
		scope.print("<used> - <not linked>\n");
		return;
	}

	int state = _machine->getState();
	SObject *sheep = (state == 1 || state == 2) ? _machine->getSheep() : nullptr;
	const char *name = "";

	if (sheep && sheep->getData())
		name = sheep->getData()->getName().c_str();

	scope.print("<used> - VM target = %s, VM signal index = %d\n", name, _signalIndex);
}

void XSheepMachine::dump(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	const char *layerName = "<no owner>";

	if (_owner)
		layerName = static_cast<Layer *>(_owner)->getLayerName().c_str();

	scope.print("owning layer: %s\n", layerName);
	scope.print("attached to sheep: %s\n", getSheepName());

	const char *stateText = "<UNKNOWN STATE>";
	bool active = false;

	switch (_state) {
	case kStateInactive:
		stateText = "inactive";
		break;
	case kStateRunning:
		stateText = "running";
		active = true;
		break;
	case kStatePaused:
		stateText = "paused";
		active = true;
		break;
	case kStateInvalid:
		stateText = "invalid";
		break;
	default:
		break;
	}

	scope.print("current state: %s\n", stateText);

	if (!active)
		return;

	if (_cursor.hasCode()) {
		scope.print("instruction pointer:");
		scope.indent();
		scope.print("code offset %d\n", (int)(_cursor._ip - _cursor._base));
		scope.print("function offset %d\n", (int)(_cursor._ip - _cursor._funcStart));
		const char *functionName = getFunctionName();

		scope.print("function is '%s'\n", functionName ? functionName : "");

		int line = getLine(-1);
		if (line == -1)
			scope.print("<debug info not available>\n");
		else
			scope.print("line number = %d\n", line);

		scope.unindent();
	} else {
		scope.print("instruction pointer: invalid\n");
	}

	scope.print("someone waiting on thread completion: %s\n", _notifyTarget ? "yes" : "no");
	scope.print("is preloading only: %s\n", _preloadOnly ? "no" : "yes");
	scope.print("is currently blocking: %s\n", _blocking ? "no" : "yes");
	scope.print("wait block currently open: %s\n", _waitBlockOpen ? "no" : "yes");
}

void XSheepMachine::dumpSummary(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	const char *stateText = "<UNKNOWN STATE>";
	bool checkCode = false;

	switch (_state) {
	case kStateInactive:
		stateText = "inactive";
		break;
	case kStateRunning:
		stateText = "running";
		checkCode = true;
		break;
	case kStatePaused:
		stateText = "paused";
		checkCode = true;
		break;
	case kStateInvalid:
		stateText = "invalid";
		break;
	default:
		break;
	}

	const char *functionName = getFunctionName();
	if (!functionName)
		functionName = "";

	if (!checkCode || !_cursor.hasCode()) {
		scope.print("%s:%s (%s)", getSheepName(), functionName, stateText);
		return;
	}

	scope.print("%s:%s (%s) at func offset %d", getSheepName(), functionName, stateText, (int)(_cursor._ip - _cursor._funcStart));

	int line = getLine(-1);
	if (line == -1)
		scope.print(" (<no debug info>)");
	else
		scope.print(" (line %d)", line);
}

void SheepCodeCursor::disassemble(Common::String *out, uint32 indent) {
	const byte *functionEnd = _funcStart + _funcLength;
	while (_ip < functionEnd) {
		*out += Common::String::format("%*s", (int)indent, "");
		SComponent::appendHexField(out, (uint32)(_ip - _funcStart), 4, false);
		*out += ": ";

		int opcode = *_ip;

		_ip++;
		SComponent::appendHexField(out, (uint32)opcode, 2, false);
		*out += " ";

		int operandCount = XSheepMachine::getOpcodeOperandCount(opcode);
		int32 operand = 0;

		if (operandCount) {
			if (_ip + 4 > _base + _size) {
				warning("SheepCodeCursor::disassemble(): the operand is outside the code");
				return;
			}

			operand = READ_LE_INT32(_ip);

			for (int k = 0; k < 4 * operandCount; k++) {
				SComponent::appendHexField(out, _ip[k], 2, false);
				*out += " ";
			}

			_ip += 4;
			*out += " ";
		} else {
			*out += "             ";
		}

		*out += XSheepMachine::getOpcodeName(opcode);

		if (operandCount) {
			*out += ", ";

			if (opcode == kSheepOpBranch || opcode == kSheepOpBranchIfZero) {
				SComponent::appendHexField(out, (uint32)operand, 4, true);
			} else if (opcode == kSheepOpPushF) {
				float floatOperand;

				memcpy(&floatOperand, &operand, sizeof(floatOperand));
				*out += Common::String::format("%gf", (double)floatOperand);
			} else {
				*out += Common::String::format("%d", (int)operand);
			}
		}

		*out += "\n";
	}

	if (_ip > functionEnd)
		warning("SheepCodeCursor::disassemble(): an operand ran past the end of the function");
}

void XSheepEngine::dumpState(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	int32 objectCount = _objectCode.getCount();
	if (objectCount) {
		scope.print("Object code (%d elements):\n", objectCount);
		scope.indent();

		for (int32 i = 0; i < objectCount; i++) {
			scope.print("Object code %d (0x%X):\n", i, (uint32)(uintptr)getSheepAt(i));
			scope.indent();
			getSheepAt(i)->dump(&scope);
			scope.unindent();
		}

		scope.unindent();
	} else {
		scope.print("Object code: <none currently allocated>\n");
	}

	int32 threadCount = _threads.getCount();
	if (threadCount) {
		scope.print("Threads (%d elements):\n", threadCount);
		scope.indent();

		for (int32 i = 0; i < threadCount; i++) {
			scope.print("Thread %d (0x%X):\n", i, (uint32)(uintptr)getThreadAt(i));
			scope.indent();
			getThreadAt(i)->dump(&scope);
			scope.unindent();
		}

		scope.unindent();
	} else {
		scope.print("Threads: <none currently allocated>\n");
	}

	int32 linkCount = (int32)_notifies.size();
	if (linkCount) {
		scope.print("Notify links (%d elements):\n", linkCount);
		scope.indent();

		for (int32 i = 0; i < linkCount; i++) {
			scope.print("Notify link %d (0x%X):\n", i, (uint32)(uintptr)&_notifies[i]);
			scope.indent();
			_notifies[i].dump(&scope);
			scope.unindent();
		}

		scope.unindent();
	} else {
		scope.print("Notify links: <none currently in queue>\n");
	}

	scope.print("Global sheep caching %s enabled\n", _disableCaching ? "is not" : "is");
}

void XSheepEngine::dumpSheep(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	int32 count = _objectCode.getCount();
	if (!count) {
		scope.print("<none currently allocated>\n");
		return;
	}

	for (int32 i = 0; i < count; i++) {
		SObject *sheep = getSheepAt(i);
		if (!sheep->getRefCount())
			continue;

		scope.print("%d (0x%X): ", i, (uint32)(uintptr)sheep);
		sheep->dumpBrief(&scope);
		scope.print("\n");
	}
}

void XSheepEngine::dumpThreads(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	int32 count = _threads.getCount();
	if (!count) {
		scope.print("<none currently allocated>\n");
		return;
	}

	for (int32 i = 0; i < count; i++) {
		XSheepMachine *machine = getThreadAt(i);
		if (!machine->getState())
			continue;

		scope.print("%d (0x%X): ", i, (uint32)(uintptr)machine);
		machine->dumpSummary(&scope);
		scope.print("\n");
	}
}

void XSheepEngine::dumpCommandsMatching(const char *text, const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	_sysExports->dumpNamesContaining(text, &scope);
}

void XSheepEngine::dumpCommandsMatchingAny(const char *text, const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	_sysExports->dumpHelpContaining(text, &scope);
}

void XSheepEngine::dumpCommands(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	_sysExports->dumpAll(&scope);
}

void XSheepEngine::dumpCommandHelp(const char *name, const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	_sysExports->dumpHelp(name, &scope);
}

void SheepEngine::dumpState(const ReportScope *parent) {
	_engine->dumpState(parent);
}

void SheepEngine::dumpSheep(const ReportScope *parent) {
	_engine->dumpSheep(parent);
}

void SheepEngine::dumpThreads(const ReportScope *parent) {
	_engine->dumpThreads(parent);
}

void SheepEngine::dumpCommandsMatching(const char *text, const ReportScope *parent) {
	_engine->dumpCommandsMatching(text, parent);
}

void SheepEngine::dumpCommandsMatchingAny(const char *text, const ReportScope *parent) {
	_engine->dumpCommandsMatchingAny(text, parent);
}

void SheepEngine::dumpCommands(const ReportScope *parent) {
	_engine->dumpCommands(parent);
}

void SheepEngine::dumpCommandHelp(const char *name, const ReportScope *parent) {
	_engine->dumpCommandHelp(name, parent);
}

void SheepDumpCallback::execute() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	switch (_dumpKind) {
	case 0:
		scope.print("Dumping active sheep objects...\n\n");
		g_engine->getApp()->getSheepEngine()->dumpSheep(&scope);
		break;
	case 1:
		scope.print("Dumping active sheep threads...\n\n");
		g_engine->getApp()->getSheepEngine()->dumpThreads(&scope);
		break;
	case 2:
		scope.print("Dumping sheep engine...\n\n");
		g_engine->getApp()->getSheepEngine()->dumpState(&scope);
		break;
	default:
		break;
	}
}

} // End of namespace Gk3

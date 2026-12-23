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
#include "gk3/dev/console.h"
#include "gk3/dev/console_command.h"
#include "gk3/dev/console_display.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/events/action_event.h"
#include "gk3/graphics/blit_fx.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

DebugMgr::DebugMgr() : _console(nullptr), _creatingConsole(false), _keyWaiting(false), _keyUsed(false) {
	memset(_flags, 0, sizeof(_flags));
}

DebugMgr::DebugMgr(int dynamicCtor) : Control(dynamicCtor), GNotifyTarget(dynamicCtor), _console(nullptr), _creatingConsole(false), _cain(dynamicCtor), _keyWaiting(false), _keyUsed(false) {
	memset(_flags, 0, sizeof(_flags));
}

DebugMgr::~DebugMgr() {
	delete _console;
}

DebugMgr *DebugMgr::createInstance() {
	return new DebugMgr(0);
}

void DebugMgr::serializeFieldsCallback(DebugMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void DebugMgr::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	persist->persistInstanceReference("mConsole", (void **)&_console, ClassInfo::findByName("Console"));
	Persist::persistBool(persist, "mCreatingConsole", &_creatingConsole, &defaultFalse);
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "DebugMgr");
	Persist::persistBool(persist, "mKeyWaiting", &_keyWaiting, &defaultFalse);
	Persist::persistBool(persist, "mKeyUsed", &_keyUsed, &defaultFalse);
	persist->persistIntStringMap("mKeyBindings", &_keyBindings, kScopePrefix);

	if (!persist->isSaving())
		memset(_flags, 0, sizeof(_flags));

	persistFlagRange(persist, 0, kLastFlag, "mFlags", "flag", "set", getDebugFlagForPersist, setDebugFlagForPersist);
}

bool DebugMgr::getDebugFlagForPersist(int flag) {
	return g_engine->getApp()->getDebugMgr()->getFlag(flag);
}

void DebugMgr::setDebugFlagForPersist(int flag, bool value) {
	g_engine->getApp()->getDebugMgr()->setFlag(flag, value);
}

bool DebugMgr::persistDebugFlag(Persist *persist, const char *name, int *value, const int *defaultValue) {
	if (persist->isTextFormat())
		return persist->persistDebugFlagText(name, value, defaultValue);

	if (persist->persistBinary(name, value, 4))
		return true;

	*value = *defaultValue;
	return false;
}

void DebugMgr::persistFlagRange(Persist *persist, int first, int last, const char *name, const char *flagKey, const char *setKey, FlagGetter getter, FlagSetter setter) {
	const int defaultZero = 0;
	const bool defaultFalse = false;
	int32 count = last - first + 1;

	persist->enterState4(name);
	Persist::persistValue(persist, "count", &count, &count);

	if (persist->isSaving()) {
		for (int flag = first; flag <= last; flag++) {
			bool set = getter(flag);
			Common::String key = Gk3Engine::toString((int32)(flag - first));

			persist->beginObject(key.c_str());
			persistDebugFlag(persist, flagKey, &flag, &defaultZero);
			Persist::persistBool(persist, setKey, &set, &defaultFalse);
			persist->endObject();
		}
	} else {
		int flag = last;
		bool set = false;

		for (int32 i = 0; i < count; i++) {
			Common::String key = Gk3Engine::toString(i);

			persist->beginObject(key.c_str());
			persistDebugFlag(persist, flagKey, &flag, &defaultZero);
			Persist::persistBool(persist, setKey, &set, &defaultFalse);
			persist->endObject();

			if (Gk3Engine::isValidDebugFlag(flag))
				setter(flag, set);
		}
	}

	persist->leaveState4();
}

void DebugMgr::initialize() {
	g_engine->getApp()->getInterfaceMgr()->getGlobalLayer()->addChildFirst(this, true);

	const Point origin(0, 0);

	_cain.setSprite(&origin, g_engine->getSprite("cain", 0, 0));
	placeKeyWaitIndicator();

	BlitFx fx;

	fx.function = 1;
	fx.alphaChannel = g_engine->getBitmap8("cain_alpha", 0);
	_cain._blitFx = fx;
	_cain._useBlitFx = true;
	_keyWaiting = false;
	_keyUsed = false;
	enable();
	setFlag(kFlagConsoleAutoHelp, true);
}

void DebugMgr::setFlag(int flag, bool value) {
	if (flag < -1 || flag > kLastFlag) {
		warning("DebugMgr::setFlag(): flag %d out of range", flag);
		return;
	}

	_flags[flag + 1] = value;
}

void DebugMgr::clearFlag(int flag) {
	setFlag(flag, false);
}

void DebugMgr::setConsoleVisible(bool visible, int arg) {
	if (isConsoleVisible() != visible) {
		if (visible)
			getConsole()->show(true, arg);
		else
			_console->hide(arg);
	}
}

void DebugMgr::hideConsole(int arg) {
	setConsoleVisible(false, arg);
}

bool DebugMgr::isConsoleVisible() const {
	if (_console)
		return _console->isVisible();

	return false;
}

void DebugMgr::toggleConsole(int arg) {
	setConsoleVisible(!isConsoleVisible(), arg);
}

void DebugMgr::printToConsole(const char *text) {
	if (!_console && _creatingConsole)
		return;

	if (*text)
		getConsole()->print(text);

	if (getFlag(kFlagConsoleAutoPopup) && !isConsoleVisible())
		setConsoleVisible(true, 0);
}

void DebugMgr::clearConsole() {
	openConsole()->getCommand()->clear();
}

void DebugMgr::clearConsoleBuffer() {
	openConsole()->getDisplay()->clear();
}

void DebugMgr::insertConsoleText(const char *text) {
	openConsole()->insertTextAtCaret(text);
}

int DebugMgr::getConsoleCaretPos() {
	return openConsole()->getCommand()->getCaretPos();
}

void DebugMgr::setConsoleCaretPos(int position) {
	openConsole()->getCommand()->setCaretPos(position);
}

void DebugMgr::insertIntoConsole(const char *text) {
	openConsole()->getCommand()->insertText(text);
}

bool DebugMgr::addAlias(const char *name, const char *command) {
	return getConsole()->getCommand()->addAlias(name, command);
}

void DebugMgr::removeAlias(const char *name) {
	getConsole()->getCommand()->removeAlias(name);
}

void DebugMgr::addTemplate(const char *name, const char *text, bool flag) {
	getConsole()->getCommand()->addTemplate(name, text, flag);
}

void DebugMgr::removeTemplate(const char *name) {
	getConsole()->getCommand()->removeTemplate(name);
}

bool DebugMgr::bindDebugKey(char key, const char *command) {
	if (!g_engine->getApp()->getSheepEngine()->checkCommandSyntax(command))
		return false;

	_keyBindings[(int32)key] = command;
	return true;
}

void DebugMgr::unbindDebugKey(char key) {
	Common::StableMap<int32, Common::String>::iterator binding = _keyBindings.find((int32)key);
	if (binding != _keyBindings.end())
		_keyBindings.erase(binding);
}

void DebugMgr::dispatchEvent(const RefPtr<ActionEvent> &event) {
	if (event->getId() > 1124 && !isConsoleVisible()) {
		if (_console)
			_console->dispatchEvent(event);
	}

	BroadcastTarget::dispatchEvent(event);
}

void DebugMgr::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	placeKeyWaitIndicator();
}

void DebugMgr::onDisable(int value) {
	_isActive = false;
	setKeyWaiting(false);
}

void DebugMgr::onEvent(int id) {
	if (id == 1128)
		setKeyWaiting(false);
}

int DebugMgr::pollKeys() {
	return _cain.isVisible();
}

int DebugMgr::onKeyDown(int key, int modifiers) {
	int result = 0;
	UITranslator *translator = g_engine->getApp()->getInterfaceMgr()->getUITranslator();

	if (_keyWaiting) {
		if (key == 27) {
			setKeyWaiting(false);
			_keyUsed = true;
			return 1;
		}

		if (key != translator->getKeyBinding(kConsoleKeyIndex)) {
			if ((uint32)key < 0x100) {
				Common::StableMap<int32, Common::String>::iterator binding = _keyBindings.find(key);
				if (binding != _keyBindings.end() && !binding->second.empty()) {
					SheepEngine *sheepEngine = g_engine->getApp()->getSheepEngine();
					bool printErrors = sheepEngine->getPrintErrors();

					sheepEngine->setPrintErrors(false);
					sheepEngine->runCommand("Debug Binding", binding->second.c_str(), nullptr, nullptr);
					sheepEngine->setPrintErrors(printErrors);
				}
			}

			_keyUsed = true;
			return 1;
		}
	} else if (key == translator->getKeyBinding(kConsoleKeyIndex) && (modifiers & 0x40000000) != 0x40000000 && (g_engine->getButtonAndModifierState(0) & 0x38) == 0) {
		setKeyWaiting(true);
		return 1;
	}

	return result;
}

int DebugMgr::onKeyUp(int key, int modifiers) {
	if (_keyWaiting && key == g_engine->getApp()->getInterfaceMgr()->getUITranslator()->getKeyBinding(kConsoleKeyIndex)) {
		if (!_keyUsed)
			toggleConsole(0);

		setKeyWaiting(false);
		return 1;
	}

	return 0;
}

int DebugMgr::onChar(int key, int modifiers) {
	return _keyWaiting;
}

void DebugMgr::onNotifyTarget(int code) {
}

void DebugMgr::setKeyWaiting(bool waiting) {
	InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

	_keyUsed = false;
	_keyWaiting = waiting;

	if (waiting == _cain.isVisible())
		return;

	if (waiting) {
		interfaceMgr->getGlobalLayer()->addChildFirst(&_cain, true);
		_cain.setVisible(true);
		interfaceMgr->setKeyCapture(this);
	} else {
		_cain.hide();
		interfaceMgr->getGlobalLayer()->removeChild(&_cain);
		interfaceMgr->releaseKeyCaptureIf(this);
	}
}

Console *DebugMgr::ensureConsole() {
	if (!_console) {
		if (_creatingConsole) {
			warning("DebugMgr::ensureConsole(): Recursive errors while creating console");
		} else {
			_creatingConsole = true;
			_console = new Console();
			_creatingConsole = false;
		}
	}

	return _console;
}

Console *DebugMgr::getConsole() {
	ensureConsole();
	return _console;
}

Console *DebugMgr::openConsole() {
	setConsoleVisible(true, 0);
	return _console;
}

void DebugMgr::placeKeyWaitIndicator() {
	const Rect &rect = _cain.getRect();
	Point position(g_engine->getScreenWidth() - (rect.right - rect.left) - 20, 20);

	_cain.moveTo(&position);
}

} // End of namespace Gk3

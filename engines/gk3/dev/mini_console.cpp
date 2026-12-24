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

#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/config/config.h"
#include "gk3/dev/mini_console.h"
#include "gk3/game/generics.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sheep/sys_exports.h"

namespace Gk3 {

MiniConsoleDisplay::MiniConsoleDisplay(int32 width) : TextControl(), _originalWidth(0), _displayBorderWidth(0) {
	ClassInfo::registerObject("MiniConsoleDisplay", this);

	init(width);
}

MiniConsoleDisplay::MiniConsoleDisplay(uint32 dynamicCtor) : TextControl((int)dynamicCtor), _originalWidth(0), _displayBorderWidth(0) {
	ClassInfo::registerObject("MiniConsoleDisplay", this);
}

MiniConsoleDisplay::~MiniConsoleDisplay() {
	ClassInfo::unregisterObject("MiniConsoleDisplay", this);
}

ClassInfo *MiniConsoleDisplay::initClassInfo() {
	static const char *const parents[] = {"TextControl"};

	return new ClassInfo("MiniConsoleDisplay", 1, 100, 500, reinterpret_cast<CreateInstanceFunction>(&MiniConsoleDisplay::createInstance), reinterpret_cast<PersistCallbackFunction>(&MiniConsoleDisplay::serializeFieldsCallback), nullptr, 1, parents);
}

void *MiniConsoleDisplay::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "MiniConsoleDisplay", kInstanceKindHeap);
}

void MiniConsoleDisplay::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

MiniConsoleDisplay *MiniConsoleDisplay::createInstance() {
	return new MiniConsoleDisplay(0u);
}

void MiniConsoleDisplay::serializeFieldsCallback(MiniConsoleDisplay *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void MiniConsoleDisplay::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mOriginalWidth", &_originalWidth, &defaultZero);
	Persist::persistValue(persist, "mBorderWidth", &_displayBorderWidth, &defaultZero);
}

void MiniConsoleDisplay::init(int32 width) {
	StaticConfig *config = g_engine->getApp()->getStaticConfig();

	config->setSection("MiniConsole");

	Common::String fontName = config->ConfigFile::getString("Display Font", "f_mconsole_display");

	_displayBorderWidth = config->getInt("Display Border", 5);

	Font *font = g_engine->getFontMgr()->getFont(fontName.c_str());
	int32 doubleBorder = 2 * _displayBorderWidth;
	int32 lineBox = font->getLineExtra() + font->getLineHeight();

	_originalWidth = width - doubleBorder;

	Rect rect(0, 0, width - doubleBorder, lineBox);

	setRect(&rect);
	setFont(font);
}

void MiniConsoleDisplay::setOuterPosition(const Point *position) {
	Point inner(_displayBorderWidth + position->x, _displayBorderWidth + position->y);

	setPosition(&inner);
}

void MiniConsoleDisplay::getOuterRect(Rect *rect) const {
	*rect = _rect;
	rect->left -= _displayBorderWidth;
	rect->right += _displayBorderWidth;
	rect->top -= _displayBorderWidth;
	rect->bottom += _displayBorderWidth;
}

void MiniConsoleDisplay::setDisplayText(const char *text) {
	Point size(_originalWidth, _rect.bottom - _rect.top);

	setSize(&size);

	Common::String copy = text;
	int32 length = (int32)copy.size();
	int32 fitting = getFittingLength(copy.c_str(), length);

	if (length > fitting)
		copy = copy.substr(0, fitting);

	setText(copy.c_str());
}

void MiniConsoleDisplay::showVersionString() {
	setDisplayText(Generics::getBuildDescription().c_str());
}

MiniConsoleCommand::MiniConsoleCommand(MiniConsoleDisplay *display, int32 width) : SingleLineEditBox(), _display(display), _commandBorderWidth(0), _maxHistory(0), _historyIndex(0) {
	ClassInfo::registerObject("MiniConsoleCommand", this);

	init(width);
}

MiniConsoleCommand::MiniConsoleCommand(int dynamicCtor) : SingleLineEditBox(dynamicCtor), _display(nullptr), _commandBorderWidth(0), _maxHistory(0), _historyIndex(0) {
	ClassInfo::registerObject("MiniConsoleCommand", this);
}

MiniConsoleCommand::~MiniConsoleCommand() {
	ClassInfo::unregisterObject("MiniConsoleCommand", this);
}

ClassInfo *MiniConsoleCommand::initClassInfo() {
	static const char *const parents[] = {"SingleLineEditBox"};

	return new ClassInfo("MiniConsoleCommand", 1, 184, 500, reinterpret_cast<CreateInstanceFunction>(&MiniConsoleCommand::createInstance), reinterpret_cast<PersistCallbackFunction>(&MiniConsoleCommand::serializeFieldsCallback), nullptr, 1, parents);
}

void *MiniConsoleCommand::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "MiniConsoleCommand", kInstanceKindHeap);
}

void MiniConsoleCommand::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

MiniConsoleCommand *MiniConsoleCommand::createInstance() {
	return new MiniConsoleCommand(0);
}

void MiniConsoleCommand::serializeFieldsCallback(MiniConsoleCommand *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void MiniConsoleCommand::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->persistInstanceReference("mDisplay", (void **)&_display, ClassInfo::findByName("MiniConsoleDisplay"));
	Persist::persistValue(persist, "mBorderWidth", &_commandBorderWidth, &defaultZero);
	Persist::persistInt(persist, "mMaxHistory", &_maxHistory, &defaultZero);
	persistHistory(persist, "mHistory", kScopeMember);
	Persist::persistValue(persist, "mHistoryIndex", &_historyIndex, &defaultZero);

	if (!persist->isSaving())
		clear();
}

bool MiniConsoleCommand::persistHistory(Persist *persist, const char *name, int32 kind) {
	bool result = true;
	PersistScope scope(persist, name, kind);
	int32 count = (int32)_history.size();
	Common::String countKey = scope.getName() + "-count";

	if (!Persist::persistInt(persist, countKey.c_str(), &count, &count))
		result = false;

	if (count < 0) {
		warning("MiniConsoleCommand::persistHistory(): negative count %d", count);
		count = 0;
	}

	_history.resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);

		if (!Persist::persistString(persist, key.c_str(), &_history[index]))
			result = false;
	}

	return result;
}

void MiniConsoleCommand::init(int32 width) {
	StaticConfig *config = g_engine->getApp()->getStaticConfig();

	config->setSection("MiniConsole");

	Common::String fontName = config->ConfigFile::getString("Command Font", "f_mconsole_command");
	uint32 caretColor = config->getColor("Command Caret Color", 0xFFC8C8);

	_commandBorderWidth = config->getInt("Command Border", 5);
	_maxHistory = config->getInt("Command Max History", 20);
	_historyIndex = -1;

	Font *font = g_engine->getFontMgr()->getFont(fontName.c_str());

	setFont(font);
	setCaretColor(caretColor);

	int32 lineHeight = font->getLineHeight();
	int32 lineExtra = font->getLineExtra();
	Rect rect(_commandBorderWidth, _commandBorderWidth, _commandBorderWidth + width - 2 * _commandBorderWidth, _commandBorderWidth + lineExtra + lineHeight);

	setRect(&rect);
}

void MiniConsoleCommand::setOuterPosition(const Point *position) {
	Point inner(_commandBorderWidth + position->x, _commandBorderWidth + position->y);

	setPosition(&inner);
}

void MiniConsoleCommand::getOuterRect(Rect *rect) const {
	*rect = _rect;
	rect->left -= _commandBorderWidth;
	rect->right += _commandBorderWidth;
	rect->top -= _commandBorderWidth;
	rect->bottom += _commandBorderWidth;
}

void MiniConsoleCommand::setHistoryIndex(int32 index) {
	int32 size = (int32)_history.size();

	if (size > 0) {
		int32 last = size - 1;
		int32 clamped = index;

		if (index >= 0) {
			if (index > last)
				clamped = last;
		} else {
			clamped = 0;
		}

		if (_historyIndex != clamped) {
			_historyIndex = clamped;

			const Common::String &entry = _history[clamped];

			setText(entry.c_str());
			setScrollPos(0);
			setCaretPos((int32)entry.size());
		}
	}
}

void MiniConsoleCommand::clear() {
	setText("");
	_historyIndex = -1;
}

void MiniConsoleCommand::insertText(const char *text) {
	const char *marker = strchr(text, '&');

	if (marker) {
		uint32 position = (uint32)(marker - text);
		Common::String copy = text;

		insertText(copy.substr(0, position).c_str());

		const char *rest = copy.c_str() + position + 1;

		if (*rest)
			SingleLineEditBox::insertText(_caretPos, rest);
	} else {
		int32 position = _caretPos;
		uint32 inserted = SingleLineEditBox::insertText(position, text);

		setCaretPos(position + (int32)inserted);
	}
}

int MiniConsoleCommand::onKeyDown(int key, int modifiers) {
	int handled = 0;
	int virtualKey = UITranslator::keyCodeToVirtualKey(key);

	if ((g_engine->getButtonAndModifierState(0) & 0x38) == 0) {
		handled = 1;

		switch (virtualKey) {
		case 13:
			execute();
			clearModified();
			break;

		case 27:
			clear();
			clearModified();
			break;

		case 38:
			setHistoryIndex(_historyIndex + 1);
			clearModified();
			break;

		case 40:
			setHistoryIndex(_historyIndex - 1);
			clearModified();
			break;

		default:
			handled = 0;
			break;
		}
	}

	bool wasModified = _modified;

	if (!handled)
		handled = SingleLineEditBox::onKeyDown(key, modifiers);

	if (!wasModified && _modified)
		_historyIndex = -1;

	return handled;
}

int MiniConsoleCommand::onChar(int key, int modifiers) {
	bool wasModified = _modified;
	bool expanded = false;
	int result = 1;

	if (key == 32 && (g_engine->getButtonAndModifierState(0) & 8) == 0)
		expanded = expandWord();

	if (!expanded)
		result = SingleLineEditBox::onChar(key, modifiers);

	if (!wasModified && _modified)
		_historyIndex = -1;

	return result;
}

void MiniConsoleCommand::execute() {
	Common::String line = _text;

	line.trim();

	if (!line.empty()) {
		Common::String command = line;

		if (!g_engine->getApp()->getGenerics()->warp(nullptr, line.c_str(), true, 1))
			command.clear();

		if (!command.empty()) {
			SheepEngine *sheepEngine = g_engine->getApp()->getSheepEngine();
			bool printErrors = sheepEngine->getPrintErrors();

			sheepEngine->setPrintErrors(false);
			sheepEngine->runCommand("Console", command.c_str(), nullptr, g_engine->getInterfaceMgr()->getGlobalLayer());
			sheepEngine->setPrintErrors(printErrors);
		}

		if (_historyIndex == -1) {
			if (_history.empty() || !Gk3Engine::stringsEqual(_history[0].c_str(), line.c_str(), Gk3Engine::kNoStringLimit)) {
				_history.insert_at(0, line);

				while ((int32)_history.size() > _maxHistory)
					_history.remove_at(_history.size() - 1);
			}
		} else if (_historyIndex != 0) {
			_history.remove_at(_historyIndex);
			_history.insert_at(0, line);
		}

		clear();
	}
}

bool MiniConsoleCommand::getWordBeforeCursor(Common::String *word) {
	word->clear();

	bool found = false;
	Common::String text = _text;
	int32 caret = _caretPos;

	if ((int32)text.size() <= caret || Common::isSpace(text[caret])) {
		int32 i = caret - 1;

		for (; i >= 0; i--) {
			char character = text[i];

			if (!Common::isAlnum(character) && character != '_' && character != '?')
				break;
		}

		int32 start = i + 1;

		if (start >= 0 && start < caret)
			*word = text.substr(start, caret - start);

		if (!word->empty())
			found = true;
	}

	return found;
}

bool MiniConsoleCommand::expandWord() {
	bool expanded = false;
	Common::String word;

	if (getWordBeforeCursor(&word)) {
		const SysExport *command = g_engine->getApp()->getSheepEngine()->getSysExports()->findExport(word.c_str(), word.size());

		if (command) {
			if (_display)
				_display->setDisplayText(command->signatureText);

			int32 length = (int32)word.size();
			int32 position = _caretPos - length;

			setCaretPos(position);
			deleteText(position, length);

			uint32 inserted = SingleLineEditBox::insertText(position, command->name);

			setCaretPos(position + (int32)inserted);

			Common::String arguments = "(";
			bool first = true;

			for (int32 i = 0; i < command->paramCount; i++) {
				int32 type = command->paramTypes[i];

				if (!first)
					arguments += ", ";

				if (type == 1) {
					arguments += "1";

					if (first)
						arguments += "&";
				} else if (type == 2) {
					arguments += "1.0";

					if (first)
						arguments += "&";
				} else if (type == 3) {
					if (first)
						arguments += "\"&\"";
					else
						arguments += "\"\"";
				}

				if (first)
					first = false;
			}

			arguments += ")";
			insertText(arguments.c_str());
			expanded = true;
		}
	}

	return expanded;
}

MiniConsole::MiniConsole() : ParentControl(), _offset(0, 0), _display(nullptr), _command(nullptr), _background(nullptr) {
	ClassInfo::registerObject("MiniConsole", this);

	rebuild();
}

MiniConsole::MiniConsole(int dynamicCtor) : ParentControl(dynamicCtor), _offset(0, 0), _display(nullptr), _command(nullptr), _background(nullptr) {
	ClassInfo::registerObject("MiniConsole", this);
}

MiniConsole::~MiniConsole() {
	ClassInfo::unregisterObject("MiniConsole", this);

	delete _display;
	delete _command;
	delete _background;
}

ClassInfo *MiniConsole::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("MiniConsole", 1, 220, 500, reinterpret_cast<CreateInstanceFunction>(&MiniConsole::createInstance), reinterpret_cast<PersistCallbackFunction>(&MiniConsole::serializeFieldsCallback), nullptr, 1, parents);
}

void *MiniConsole::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "MiniConsole", kInstanceKindHeap);
}

void MiniConsole::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

MiniConsole *MiniConsole::createInstance() {
	return new MiniConsole(0);
}

void MiniConsole::serializeFieldsCallback(MiniConsole *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void MiniConsole::serializeFields(Persist *persist, int version) {
	Persist::persistPointWithDefault(persist, "mOffset", &_offset.x);
	persist->persistInstanceReference("mDisplay", (void **)&_display, ClassInfo::findByName("MiniConsoleDisplay"));
	persist->persistInstanceReference("mCommand", (void **)&_command, ClassInfo::findByName("MiniConsoleCommand"));
	persist->persistInstanceReference("mBackground", (void **)&_background, ClassInfo::findByName("BackgroundControl"));
}

void MiniConsole::rebuild() {
	StaticConfig *config = g_engine->getApp()->getStaticConfig();

	config->setSection("MiniConsole");

	int32 xOffset = config->getInt("Console X Offset", 5);
	int32 yOffset = config->getInt("Console Y Offset", 5);
	int32 width = config->getInt("Console Width", 45);
	Common::String backgroundName = config->ConfigFile::getString("Console Background", "minisnaky");
	bool transparent = config->ConfigFile::getBool("Console Transparent", false);
	int32 screenWidth = g_engine->getScreenWidth();
	int32 screenHeight = g_engine->getScreenHeight();

	_offset.x = xOffset * screenWidth / 100;
	_offset.y = screenHeight * yOffset / 100;

	int32 pixelWidth = width * screenWidth / 100;

	if (_display) {
		_display->init(pixelWidth);
	} else {
		_display = new MiniConsoleDisplay(pixelWidth);
		addChildLast(_display, true);
		_display->setVisible(true);
	}

	Point origin(0, 0);
	Rect displayRect;

	_display->setOuterPosition(&origin);
	_display->getOuterRect(&displayRect);

	if (_command) {
		_command->init(pixelWidth);
	} else {
		_command = new MiniConsoleCommand(_display, pixelWidth);
		addChildLast(_command, true);
		_command->setVisible(true);
	}

	Point commandPosition(displayRect.left, displayRect.bottom);
	Rect commandRect;

	_command->setOuterPosition(&commandPosition);
	_command->getOuterRect(&commandRect);
	commandRect.unite(&displayRect);
	setRect(&commandRect);
	setCursor(g_engine->getApp()->getCursorMgr()->getSpec(nullptr, 1));
	setToolTipText("");

	if (_background) {
		removeChild(_background);
		delete _background;
	}

	if (backgroundName.empty() || transparent) {
		_background = nullptr;
	} else {
		_background = new BackgroundControl(&commandRect);

		Point tileOffset(2, 2);

		_background->setBackground(g_engine->getSprite(backgroundName.c_str(), 0, 0), &tileOffset, 0, 0x7FFFFFFF, 0x7FFFFFFF);
		_background->_extraRight = 2;
		_background->_extraBottom = 2;
		_background->recalcTiling();
		addChildLast(_background, true);
		_background->setVisible(true);
	}

	moveTo(&_offset);
}

void MiniConsole::show(bool visible) {
	Layer *globalLayer = g_engine->getInterfaceMgr()->getGlobalLayer();

	if (visible) {
		globalLayer->addChildFirst(this, true);
		_display->showVersionString();
	}

	setVisible(visible);

	if (!visible) {
		globalLayer->removeChild(this);
		disable();
	}
}

void MiniConsole::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	rebuild();
}

int MiniConsole::onKeyDown(int key, int modifiers) {
	int handled = forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);

	if (!handled && (g_engine->getButtonAndModifierState(0) & 0x38) == 0x20) {
		Point position(_rect.left, _rect.top);

		handled = 1;

		switch (UITranslator::keyCodeToVirtualKey(key)) {
		case 37:
			position.x = _offset.x;
			break;

		case 38:
			position.y = _offset.y;
			break;

		case 39:
			position.x = g_engine->getScreenWidth() - _offset.x - (_rect.right - _rect.left);
			break;

		case 40:
			position.y = g_engine->getScreenHeight() - _offset.y - (_rect.bottom - _rect.top);
			break;

		default:
			return 0;
		}

		moveTo(&position);
	}

	return handled;
}

int MiniConsole::pollKeys() {
	forwardPollKeys(&EventHandler::pollKeys);
	return 1;
}

int MiniConsole::onLeftDown(const Point *point) {
	forwardPointEvent(point, &EventHandler::onLeftDown);
	return 1;
}

int MiniConsole::onMiddleDown(const Point *point) {
	forwardPointEvent(point, &EventHandler::onMiddleDown);
	return 1;
}

int MiniConsole::onRightDown(const Point *point) {
	forwardPointEvent(point, &EventHandler::onRightDown);
	return 1;
}

int MiniConsole::onMouseMove(const Point *point) {
	forwardPointEvent(point, &EventHandler::onMouseMove);
	return 1;
}

int MiniConsole::onLeftUp(const Point *point) {
	forwardPointEvent(point, &EventHandler::onLeftUp);
	return 1;
}

int MiniConsole::onMiddleUp(const Point *point) {
	forwardPointEvent(point, &EventHandler::onMiddleUp);
	return 1;
}

int MiniConsole::onRightUp(const Point *point) {
	forwardPointEvent(point, &EventHandler::onRightUp);
	return 1;
}

int MiniConsole::onLeftClick(const Point *point, int buttons) {
	forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
	return 1;
}

int MiniConsole::onRightClick(const Point *point, int buttons) {
	forwardPointButtonsEvent(point, buttons, &EventHandler::onRightClick);
	return 1;
}

int MiniConsole::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onMouseMoveWithButtons);
	return 1;
}

int MiniConsole::onDragBegin(const Point *point, const Point *delta, int buttons) {
	forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin);
	return 1;
}

int MiniConsole::onDrag(const Point *point, const Point *delta, int buttons) {
	forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag);
	return 1;
}

int MiniConsole::onDragEnd(const Point *point, int buttons) {
	forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd);
	return 1;
}

} // End of namespace Gk3

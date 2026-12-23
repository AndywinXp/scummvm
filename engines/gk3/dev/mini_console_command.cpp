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
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/config/static_config.h"
#include "gk3/dev/mini_console_command.h"
#include "gk3/dev/mini_console_display.h"
#include "gk3/game/generics.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sheep/sys_exports.h"

namespace Gk3 {

MiniConsoleCommand::MiniConsoleCommand(MiniConsoleDisplay *display, int32 width) : SingleLineEditBox(), _display(display), _commandBorderWidth(0), _maxHistory(0), _historyIndex(0) {
	init(width);
}

MiniConsoleCommand::MiniConsoleCommand(int dynamicCtor) : SingleLineEditBox(dynamicCtor), _display(nullptr), _commandBorderWidth(0), _maxHistory(0), _historyIndex(0) {
}

MiniConsoleCommand::~MiniConsoleCommand() {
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

} // End of namespace Gk3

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
#include "gk3/base/string_tokenizer.h"
#include "gk3/config/static_config.h"
#include "gk3/dev/console_command.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sheep/sys_exports.h"

namespace Gk3 {

ConsoleCommand::ConsoleCommand(int32 x, int32 width) : SingleLineEditBox(), _commandBorderWidth(0), _maxHistory(0), _historyIndex(0) {
	init(x, width);
}

ConsoleCommand::ConsoleCommand(int dynamicCtor) : SingleLineEditBox(dynamicCtor), _commandBorderWidth(0), _maxHistory(0), _historyIndex(0) {
}

ConsoleCommand::~ConsoleCommand() {
}

ConsoleCommand *ConsoleCommand::createInstance() {
	return new ConsoleCommand(0);
}

void ConsoleCommand::serializeFieldsCallback(ConsoleCommand *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ConsoleCommand::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mBorderWidth", &_commandBorderWidth, &defaultZero);
	Persist::persistInt(persist, "mMaxHistory", &_maxHistory, &defaultZero);
	persistAliases(persist, "mAliases", kScopePrefix);
	persistTemplates(persist, "mTemplates", kScopeMember);
	persistHistory(persist, "mHistory", kScopeMember);
	Persist::persistValue(persist, "mHistoryIndex", &_historyIndex, &defaultZero);

	if (!persist->isSaving())
		clear();
}

bool ConsoleCommand::persistAliases(Persist *persist, const char *name, int32 kind) {
	bool result = true;
	PersistScope scope(persist, name, kind);
	const int32 defaultZero = 0;
	Common::String countKey = scope.getName() + "-count";

	if (persist->isSaving()) {
		int32 count = (int32)_aliases.size();
		int32 index = 0;

		if (!Persist::persistInt(persist, countKey.c_str(), &count, &defaultZero))
			result = false;

		for (AliasMap::iterator it = _aliases.begin(); it != _aliases.end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key = it->first;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!Persist::persistString(persist, keyName.c_str(), &key))
				result = false;

			if (!Persist::persistStringFlagged(persist, valueName.c_str(), &it->second))
				result = false;

			index++;
		}
	} else {
		int32 count = 0;

		if (!Persist::persistInt(persist, countKey.c_str(), &count, &defaultZero))
			result = false;

		_aliases.clear();

		Common::String key;
		Common::String value;

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!Persist::persistString(persist, keyName.c_str(), &key))
				result = false;

			if (!Persist::persistStringFlagged(persist, valueName.c_str(), &value))
				result = false;

			_aliases[key] = value;
		}
	}

	return result;
}

bool ConsoleCommand::persistTemplates(Persist *persist, const char *name, int32 kind) {
	bool result = true;
	PersistScope scope(persist, name, kind);
	const int32 defaultZero = 0;
	const bool defaultFalse = false;
	Common::String countKey = scope.getName() + "-count";

	if (persist->isSaving()) {
		int32 count = (int32)_templates.size();
		int32 index = 0;

		if (!Persist::persistInt(persist, countKey.c_str(), &count, &defaultZero))
			result = false;

		for (TemplateMap::iterator it = _templates.begin(); it != _templates.end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key = it->first;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!Persist::persistString(persist, keyName.c_str(), &key))
				result = false;

			persist->beginObject(valueName.c_str());

			if (!Persist::persistString(persist, "first", &it->second.text))
				result = false;

			if (!Persist::persistBool(persist, "second", &it->second.removeName, &defaultFalse))
				result = false;

			persist->endObject();
			index++;
		}
	} else {
		int32 count = 0;

		if (!Persist::persistInt(persist, countKey.c_str(), &count, &defaultZero))
			result = false;

		_templates.clear();

		Common::String key;
		ConsoleTemplate entry;

		entry.removeName = false;

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!Persist::persistString(persist, keyName.c_str(), &key))
				result = false;

			persist->beginObject(valueName.c_str());

			if (!Persist::persistString(persist, "first", &entry.text))
				result = false;

			if (!Persist::persistBool(persist, "second", &entry.removeName, &defaultFalse))
				result = false;

			persist->endObject();
			_templates[key] = entry;
		}
	}

	return result;
}

bool ConsoleCommand::persistHistory(Persist *persist, const char *name, int32 kind) {
	bool result = true;
	PersistScope scope(persist, name, kind);
	int32 count = (int32)_history.size();
	Common::String countKey = scope.getName() + "-count";

	if (!Persist::persistInt(persist, countKey.c_str(), &count, &count))
		result = false;

	if (count < 0) {
		warning("ConsoleCommand::persistHistory(): negative count %d", count);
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

void ConsoleCommand::init(int32 x, int32 width) {
	StaticConfig *config = g_engine->getApp()->getStaticConfig();

	config->setSection("Console");

	Common::String fontName = config->ConfigFile::getString("Command Font", "f_console_command");
	uint32 caretColor = config->getColor("Command Caret Color", 0xFFC8C8);

	_commandBorderWidth = config->getInt("Command Border", 2);
	_maxHistory = config->getInt("Command Max History", 40);
	_historyIndex = -1;

	Font *font = g_engine->getFontMgr()->getFont(fontName.c_str());

	setFont(font);
	setCaretColor(caretColor);

	int32 lineBox = font->getLineExtra() + font->getLineHeight();
	Rect rect(_commandBorderWidth + x, -(lineBox + _commandBorderWidth), width - 2 * _commandBorderWidth + _commandBorderWidth + x, -_commandBorderWidth);

	setRect(&rect);
	addAlias("?", "HelpConsole()");
	addAlias("help", "HelpConsole()");
}

void ConsoleCommand::getOuterRect(Rect *rect) const {
	*rect = _rect;
	rect->left -= _commandBorderWidth;
	rect->right += _commandBorderWidth;
	rect->top -= _commandBorderWidth;
	rect->bottom += _commandBorderWidth;
}

void ConsoleCommand::setHistoryIndex(int32 index) {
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

void ConsoleCommand::clear() {
	setText("");
	_historyIndex = -1;
}

bool ConsoleCommand::addAlias(const char *name, const char *command) {
	bool result = false;

	if (!*command) {
		removeAlias(name);
	} else if (g_engine->getApp()->getSheepEngine()->checkCommandSyntax(command)) {
		_aliases[name] = command;
		result = true;
	}

	return result;
}

void ConsoleCommand::removeAlias(const char *name) {
	AliasMap::iterator found = _aliases.find(name);

	if (found != _aliases.end())
		_aliases.erase(found);
}

void ConsoleCommand::addTemplate(const char *name, const char *text, bool removeName) {
	if (*text) {
		StringTokenizer tokenizer("|", name, false);
		Common::String token;

		while (tokenizer.getToken(&token, true)) {
			if (!token.empty()) {
				ConsoleTemplate entry;

				entry.text = text;
				entry.removeName = removeName;
				_templates[token] = entry;
			}
		}
	} else {
		removeTemplate(name);
	}
}

void ConsoleCommand::removeTemplate(const char *name) {
	StringTokenizer tokenizer("|", name, false);
	Common::String token;

	while (tokenizer.getToken(&token, true)) {
		if (!token.empty()) {
			TemplateMap::iterator found = _templates.find(token);

			if (found != _templates.end())
				_templates.erase(found);
		}
	}
}

void ConsoleCommand::insertText(const char *text) {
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

int ConsoleCommand::onKeyDown(int key, int modifiers) {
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

int ConsoleCommand::onChar(int key, int modifiers) {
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

int ConsoleCommand::onLeftClick(const Point *point, int buttons) {
	return 1;
}

int ConsoleCommand::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	return 1;
}

int ConsoleCommand::onDragBegin(const Point *point, const Point *delta, int buttons) {
	return 1;
}

int ConsoleCommand::onDrag(const Point *point, const Point *delta, int buttons) {
	return 1;
}

int ConsoleCommand::onDragEnd(const Point *point, int buttons) {
	return 1;
}

void ConsoleCommand::execute() {
	Common::String line = _text;

	line.trim();

	if (!line.empty()) {
		Gk3Engine::report(__FILE__, __LINE__, 13, 0, "console command: '%s'\n", line.c_str());

		Common::String command = line;
		AliasMap::iterator alias = _aliases.find(line);

		if (alias != _aliases.end())
			command = alias->second;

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
	} else {
		g_engine->getApp()->getDebugMgr()->printToConsole("----------------------------------------\n");
	}
}

bool ConsoleCommand::getWordBeforeCursor(Common::String *word) {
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

bool ConsoleCommand::expandWord() {
	bool expanded = false;
	Common::String word;

	if (getWordBeforeCursor(&word)) {
		Common::String name = word;
		bool showHelp = false;

		if (name[name.size() - 1] == '?') {
			showHelp = true;
			name.deleteLastChar();
		}

		SysExports *sysExports = g_engine->getApp()->getSheepEngine()->getSysExports();
		TemplateMap::iterator found = _templates.find(name);
		const SysExport *command = nullptr;

		if (found == _templates.end()) {
			command = sysExports->findExport(name.c_str(), name.size());

			if (command) {
				int32 position = _caretPos - (int32)word.size();

				setCaretPos(position);
				deleteText(position, (int32)word.size());

				uint32 inserted = SingleLineEditBox::insertText(position, command->name);

				setCaretPos(position + (int32)inserted);
			}
		} else {
			if (found->second.removeName) {
				int32 position = _caretPos - (int32)word.size();

				setCaretPos(position);
				deleteText(position, (int32)word.size());
			}

			command = sysExports->findExport(found->second.text.c_str(), found->second.text.size());

			if (command) {
				int32 position = _caretPos;

				setScrollPos(0);

				uint32 inserted = SingleLineEditBox::insertText(position, command->name);

				setCaretPos(position + (int32)inserted);
			} else {
				insertText(found->second.text.c_str());
				expanded = true;
			}
		}

		if (command) {
			if (showHelp)
				Gk3Engine::report(__FILE__, __LINE__, 13, 0, "-----\n[%s]: %s\n", command->name, command->help);

			if (g_engine->getDebugManagerFlag(2)) {
				if (showHelp)
					Gk3Engine::reportRaw(__FILE__, __LINE__, 13, 0, "-----\n", -1);

				Gk3Engine::report(__FILE__, __LINE__, 13, 0, "%s\n", command->signatureText);
			}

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

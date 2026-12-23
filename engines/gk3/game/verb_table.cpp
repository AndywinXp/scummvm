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

#include "gk3/gk3.h"
#include "gk3/game/verb_table.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/g_stream.h"

namespace Gk3 {

static const int32 kVerbLineBufferSize = 512;

VerbTable::VerbTable() {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int handleStorage = 0;
	int fileHandle = *fileMgr->open(&handleStorage, "verbs.txt", 1);
	if (!fileHandle) {
		if (Gk3Engine::isDeveloperMode())
			warning("VerbTable::VerbTable(): unable to load verb file: verbs.txt");

		return;
	}

	g_engine->setLineSource("verbs.txt", 0);

	GFileStream stream(fileHandle);
	char line[kVerbLineBufferSize];
	int32 lineNumber = 0;
	while (Gk3Engine::readConfigLine(&stream, line, kVerbLineBufferSize, &lineNumber)) {
		g_engine->setLineNumber(lineNumber);

		if (!Gk3Engine::isSectionLine(line) && !Gk3Engine::isBlankLine(line) && !Gk3Engine::isCommentLine(line))
			parseLine(line);
	}

	fileMgr->close(fileHandle);
}

VerbTable::~VerbTable() {
}

VerbTable *VerbTable::instance() {
	VerbTable *table = g_engine->getVerbTableInstance();
	if (!table) {
		table = new VerbTable();
		g_engine->setVerbTableInstance(table);
	}

	return table;
}

VerbEntry *VerbTable::getEntry(int verb) {
	int index = Gk3Engine::verbToIndex(verb);
	if (index < 0 || index >= kVerbCount) {
		warning("VerbTable::getEntry(): verb %d is outside the table", verb);
		return &_entries[0];
	}

	return &_entries[index];
}

bool VerbTable::parseLine(char *line) {
	char text[Gk3Engine::kLineTokenSize];
	int32 tokenCount = 0;
	bool failed = false;
	char *token = g_engine->nextCommaToken(line);
	while (token) {
		if (tokenCount >= Gk3Engine::kLineTokenCount) {
			if (Gk3Engine::isDeveloperMode())
				warning("VerbTable::parseLine(): too many tokens, line: %d, file: %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			return false;
		}

		Common::strlcpy(g_engine->getLineToken(tokenCount), token, Gk3Engine::kLineTokenSize);
		tokenCount++;
		token = g_engine->nextCommaToken(nullptr);
	}

	g_engine->parseFirstToken(g_engine->getLineToken(0), text);

	int verb = 0;
	Gk3Engine::stringToVerb(text, &verb);

	if (!verb) {
		if (Gk3Engine::isDeveloperMode())
			warning("VerbTable::parseLine(): unknown verb %s, line: %d, file: %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	VerbEntry *entry = getEntry(verb);

	for (int32 index = 1; index < tokenCount; index++) {
		bool stop = false;

		if (!g_engine->parseFirstToken(g_engine->getLineToken(index), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("VerbTable::parseLine(): error reading verb, line: %d, file: %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (Gk3Engine::stringsEqualIgnoreCase(text, "cursor")) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				entry->cursorName = text;
		} else if (Gk3Engine::stringsEqualIgnoreCase(text, "up")) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				entry->upIcon = text;
		} else if (Gk3Engine::stringsEqualIgnoreCase(text, "down")) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				entry->downIcon = text;
		} else if (Gk3Engine::stringsEqualIgnoreCase(text, "hover")) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				entry->hoverIcon = text;
		} else if (Gk3Engine::stringsEqualIgnoreCase(text, "disable")) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				entry->disabledIcon = text;
		} else if (Gk3Engine::stringsEqualIgnoreCase(text, "type")) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed) {
				int type = 0;

				if (Gk3Engine::stringsEqualIgnoreCase(text, "normal")) {
					type = 0;
				} else if (Gk3Engine::stringsEqualIgnoreCase(text, "topic")) {
					type = 1;
				} else if (Gk3Engine::stringsEqualIgnoreCase(text, "recurringTopic")) {
					type = 4;
				} else if (Gk3Engine::stringsEqualIgnoreCase(text, "inventory")) {
					type = 2;
				} else if (Gk3Engine::stringsEqualIgnoreCase(text, "chat")) {
					type = 3;
				} else if (Gk3Engine::stringsEqualIgnoreCase(text, "coded")) {
					type = 5;
				} else {
					failed = true;
					stop = true;
					type = 5;

					if (Gk3Engine::isDeveloperMode())
						warning("VerbTable::parseLine(): unknown verb type: %s, line: %d, file: %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());
				}

				entry->verbType = type;
			}
		} else {
			failed = true;
			stop = true;
		}

		if (stop) {
			if (Gk3Engine::isDeveloperMode())
				warning("VerbTable::parseLine(): error reading %s, line: %d, file: %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			return false;
		}
	}

	return !failed;
}

const char *VerbTable::getEntryCursor(int verb) {
	return getEntry(verb)->getCursor(verb);
}

const char *VerbTable::getEntryUpIcon(int verb) {
	return getEntry(verb)->getUpIcon(verb);
}

const char *VerbTable::getEntryDownIcon(int verb) {
	return getEntry(verb)->getDownIcon(verb);
}

const char *VerbTable::getEntryHoverIcon(int verb) {
	return getEntry(verb)->getHoverIcon(verb);
}

const char *VerbTable::getEntryDisabledIcon(int verb) {
	return getEntry(verb)->getDisabledIcon(verb);
}

int VerbTable::getEntryType(int verb) {
	return getEntry(verb)->verbType;
}

bool VerbTable::entryHasIcon(int verb) {
	return *getEntry(verb)->upIcon.c_str() != '\0';
}

bool VerbTable::isValid(int verb) {
	return verb >= 0 && verb <= 345;
}

const char *VerbTable::getCursor(int verb) {
	return instance()->getEntryCursor(verb);
}

const char *VerbTable::getUpIcon(int verb) {
	return instance()->getEntryUpIcon(verb);
}

const char *VerbTable::getDownIcon(int verb) {
	return instance()->getEntryDownIcon(verb);
}

const char *VerbTable::getHoverIcon(int verb) {
	return instance()->getEntryHoverIcon(verb);
}

const char *VerbTable::getDisabledIcon(int verb) {
	return instance()->getEntryDisabledIcon(verb);
}

int VerbTable::getType(int verb) {
	return instance()->getEntryType(verb);
}

bool VerbTable::hasIcon(int verb) {
	return instance()->entryHasIcon(verb);
}

bool VerbTable::isTopic(int verb) {
	return getType(verb) == 1 || getType(verb) == 4;
}

bool VerbTable::isRecurringTopic(int verb) {
	return getType(verb) == 4;
}

bool VerbTable::isInventoryItem(int verb) {
	return getType(verb) == 2;
}

bool VerbTable::isCoded(int verb) {
	return getType(verb) == 5;
}

} // End of namespace Gk3

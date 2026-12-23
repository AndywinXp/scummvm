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

#ifndef GK3_GAME_VERB_TABLE_H
#define GK3_GAME_VERB_TABLE_H

#include "common/scummsys.h"

#include "gk3/game/verb_entry.h"

namespace Gk3 {

class VerbTable {
public:
	enum {
		kVerbCount = 346
	};

	VerbTable();
	~VerbTable();

	static VerbTable *instance();

	bool parseLine(char *line);
	const char *getEntryCursor(int verb);
	const char *getEntryUpIcon(int verb);
	const char *getEntryDownIcon(int verb);
	const char *getEntryHoverIcon(int verb);
	const char *getEntryDisabledIcon(int verb);
	int getEntryType(int verb);
	bool entryHasIcon(int verb);

	static bool isValid(int verb);
	static const char *getCursor(int verb);
	static const char *getUpIcon(int verb);
	static const char *getDownIcon(int verb);
	static const char *getHoverIcon(int verb);
	static const char *getDisabledIcon(int verb);
	static int getType(int verb);
	static bool hasIcon(int verb);
	static bool isTopic(int verb);
	static bool isRecurringTopic(int verb);
	static bool isInventoryItem(int verb);
	static bool isCoded(int verb);

private:
	VerbEntry *getEntry(int verb);

	VerbEntry _entries[kVerbCount];
};

} // End of namespace Gk3

#endif // GK3_GAME_VERB_TABLE_H

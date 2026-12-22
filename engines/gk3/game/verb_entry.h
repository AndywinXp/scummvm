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

#ifndef GK3_GAME_VERB_ENTRY_H
#define GK3_GAME_VERB_ENTRY_H

#include "common/scummsys.h"
#include "common/str.h"

namespace Gk3 {

class VerbEntry {
public:
	VerbEntry();

	const char *getCursor(int verb);
	const char *getUpIcon(int verb);
	const char *getDownIcon(int verb);
	const char *getHoverIcon(int verb);
	const char *getDisabledIcon(int verb);

	Common::String cursorName;
	Common::String upIcon;
	Common::String downIcon;
	Common::String hoverIcon;
	Common::String disabledIcon;
	int verbType;
	bool warnedNoCursor;
	bool warnedNoUpIcon;
	bool warnedNoDownIcon;
	bool warnedNoHoverIcon;
	bool warnedNoDisabledIcon;
};

} // End of namespace Gk3

#endif // GK3_GAME_VERB_ENTRY_H

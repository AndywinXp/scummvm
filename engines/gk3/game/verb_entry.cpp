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
#include "gk3/game/verb_entry.h"

namespace Gk3 {

VerbEntry::VerbEntry() {
	verbType = 5;
	warnedNoCursor = false;
	warnedNoUpIcon = false;
	warnedNoDownIcon = false;
	warnedNoHoverIcon = false;
	warnedNoDisabledIcon = false;
}

const char *VerbEntry::getCursor(int verb) {
	const char *name = cursorName.c_str();
	if (!*name) {
		name = "c_zoom";

		if (!warnedNoCursor) {
			warnedNoCursor = true;

			if (Gk3Engine::isDeveloperMode())
				warning("VerbEntry::getCursor(): no cursor defined for verb %s", Gk3Engine::verbToString(verb));
		}
	}

	return name;
}

const char *VerbEntry::getUpIcon(int verb) {
	const char *name = upIcon.c_str();
	if (!*name) {
		name = "i_unknownu";

		if (!warnedNoUpIcon) {
			warnedNoUpIcon = true;

			if (Gk3Engine::isDeveloperMode())
				warning("VerbEntry::getUpIcon(): no up icon defined for verb %s", Gk3Engine::verbToString(verb));
		}
	}

	return name;
}

const char *VerbEntry::getDownIcon(int verb) {
	const char *name = downIcon.c_str();
	if (!*name) {
		name = "i_unknownd";

		if (!warnedNoDownIcon) {
			warnedNoDownIcon = true;

			if (Gk3Engine::isDeveloperMode())
				warning("VerbEntry::getDownIcon(): no down icon defined for verb %s", Gk3Engine::verbToString(verb));
		}
	}

	return name;
}

const char *VerbEntry::getHoverIcon(int verb) {
	const char *name = hoverIcon.c_str();
	if (!*name) {
		name = getUpIcon(verb);

		if (!warnedNoHoverIcon) {
			warnedNoHoverIcon = true;

			if (Gk3Engine::isDeveloperMode())
				warning("VerbEntry::getHoverIcon(): no hover icon defined for verb %s", Gk3Engine::verbToString(verb));
		}
	}

	return name;
}

const char *VerbEntry::getDisabledIcon(int verb) {
	const char *name = disabledIcon.c_str();
	if (!*name)
		return getUpIcon(verb);

	return name;
}

} // End of namespace Gk3

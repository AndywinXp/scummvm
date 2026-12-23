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

#include "gk3/gk3.h"

namespace Gk3 {

struct KeyNameEntry {
	const char *name;
	int code;
};

static const int32 kKeyNameCount = 49;

static const KeyNameEntry kKeyNames[kKeyNameCount] = {
	{ "alt", 18 }, { "backspace", 8 }, { "capslock", 20 }, { "control", 17 }, { "delete", 46 },
	{ "down", 40 }, { "end", 35 }, { "enter", 13 }, { "escape", 27 }, { "f1", 112 },
	{ "f10", 121 }, { "f11", 122 }, { "f12", 123 }, { "f2", 113 }, { "f3", 114 },
	{ "f4", 115 }, { "f5", 116 }, { "f6", 117 }, { "f7", 118 }, { "f8", 119 },
	{ "f9", 120 }, { "home", 36 }, { "insert", 45 }, { "left", 37 }, { "numlock", 144 },
	{ "numpad*", 106 }, { "numpad+", 107 }, { "numpad-", 109 }, { "numpad.", 110 }, { "numpad/", 111 },
	{ "numpad0", 96 }, { "numpad1", 97 }, { "numpad2", 98 }, { "numpad3", 99 }, { "numpad4", 100 },
	{ "numpad5", 101 }, { "numpad6", 102 }, { "numpad7", 103 }, { "numpad8", 104 }, { "numpad9", 105 },
	{ "pagedown", 34 }, { "pageup", 33 }, { "pause", 19 }, { "right", 39 }, { "scrolllock", 145 },
	{ "shift", 16 }, { "space", 32 }, { "tab", 9 }, { "up", 38 }
};

int Gk3Engine::lookupKeyCode(const char *name) {
	int32 count = kKeyNameCount;
	int32 base = 0;

	do {
		int32 half = count / 2;
		if (scumm_stricmp(kKeyNames[base + half].name, name) >= 0) {
			count = half;
		} else {
			base += half + 1;
			count -= half + 1;
		}
	} while (count > 0);

	if (base == kKeyNameCount)
		return 0;

	return kKeyNames[base].code;
}

const char *Gk3Engine::keyCodeToName(int code) {
	for (int32 i = 0; i < kKeyNameCount; i++) {
		if (kKeyNames[i].code == code)
			return kKeyNames[i].name;
	}

	return nullptr;
}

} // End of namespace Gk3

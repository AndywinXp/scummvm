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

namespace Gk3 {

struct ExeString {
	int32 id;
	const char *text;
};

static const ExeString kExeStrings[] = {
	{ 0x3F3, "[Empty]" },
	{ 0x13BA, "Write error" },
	{ 0x13BB, "Read error" },
	{ 0x13BC, "Cannot create save file" },
	{ 0x13BD, "File not found" },
	{ 0x13BE, "Unrecognized format (not a Gabriel Knight 3 save file)" },
	{ 0x13BF, "Corruption detected in save file" },
	{ 0x13C0, "Client code: unable to handle this save file version" },
	{ 0x13C1, "Core code: unable to handle this save file version" },
	{ 0x13C2, "Unknown error" },
	{ 0x13CE, "An error occurred while %s the game: '%s'" },
	{ 0x13CF, "saving" },
	{ 0x13D0, "loading" },
	{ 0x5A3E, "Low" },
	{ 0x5A3F, "Medium" },
	{ 0x5A40, "High" },
	{ 0x5A41, "Low" },
	{ 0x5A42, "Medium" },
	{ 0x5A43, "High" }
};

Common::String Gk3Engine::getExeString(int32 id) {
	for (uint32 i = 0; i < ARRAYSIZE(kExeStrings); i++) {
		if (kExeStrings[i].id == id)
			return kExeStrings[i].text;
	}

	warning("Gk3Engine::getExeString(): string 0x%X is not in the table", id);
	return Common::String();
}

} // End of namespace Gk3

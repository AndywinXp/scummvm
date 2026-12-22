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
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

void Gk3Engine::reportMissingResource(const char *kind, const char *name) {
	if (!_usedDefaultRes)
		errorBox(Common::String::format("%s '%s' not found. Other missing resources will be listed in the error log", kind, name));

	_usedDefaultRes = true;
	warning("%s '%s' not found.", kind, name);
}

void Gk3Engine::fatalReadError(const char *name) {
	char path[300];

	if (_fileMgr && _fileMgr->findResourcePath(name, path, 300) && path[0])
		error("Error reading %s", path);
	else
		error("Error reading %s", name);
}

void Gk3Engine::onOutOfMemory() {
	error("Out of memory.");
}

} // End of namespace Gk3

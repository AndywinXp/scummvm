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

#include "common/config-manager.h"
#include "common/fs.h"

#include "gk3/gk3.h"

namespace Gk3 {

Common::String Gk3Engine::findWritableDirectory(bool trailingSeparator) {
	Common::String directory;

	if (ConfMan.hasKey("savepath"))
		directory = ConfMan.getPath("savepath").toString();

	if (trailingSeparator && !directory.empty() && directory.lastChar() != '/')
		directory += '/';

	return directory;
}

Common::String Gk3Engine::makeUniqueFilePath(const char *prefix, const char *suffix, const char *directory, int32 maxCount) {
	Common::String base;

	if (directory && *directory) {
		base = directory;
		if (base.lastChar() != '\\' && base.lastChar() != '/')
			base += '/';
	} else {
		base = findWritableDirectory(true);
	}

	Common::String stem = prefix && *prefix ? prefix : "file_";

	for (int32 i = 0; i < maxCount; i++) {
		Common::String path = base + Common::String::format("%s%03d%s", stem.c_str(), i, suffix);
		if (!Common::FSNode(Common::Path(path)).exists())
			return path;
	}

	return Common::String();
}

Common::String Gk3Engine::makeScreenShotPath() {
	Common::String prefix = g_engine->getStringDefaultSection("ScreenShotBase", true) + "_";
	return makeUniqueFilePath(prefix.c_str(), ".png", nullptr, 1000);
}

Common::String Gk3Engine::makeSaveGamePath() {
	return makeUniqueFilePath("save_", ".gk3", nullptr, 1000);
}

} // End of namespace Gk3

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

#include "common/algorithm.h"
#include "common/array.h"
#include "common/file.h"
#include "common/path.h"
#include "common/str.h"

#include "gk3/console.h"
#include "gk3/gk3.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/reg_exp.h"
#include "gk3/resources/barn_file_mgr.h"
#include "gk3/resources/file_mgrs.h"

namespace Gk3 {

Gk3Debugger::Gk3Debugger() : GUI::Debugger() {
	registerCmd("listresources", WRAP_METHOD(Gk3Debugger, cmdListResources));
	registerCmd("showimage", WRAP_METHOD(Gk3Debugger, cmdShowImage));
}

Gk3Debugger::~Gk3Debugger() {
}

bool Gk3Debugger::lessIgnoreCase(const Common::String &first, const Common::String &second) {
	return first.compareToIgnoreCase(second) < 0;
}

bool Gk3Debugger::cmdListResources(int argc, const char **argv) {
	BarnFileMgr *barnFileMgr = g_engine->getBarnFileMgr();
	if (!barnFileMgr) {
		debugPrintf("The barn file manager is not available\n");
		return true;
	}

	Common::String fileName = "gk3.log";

	if (argc > 1 && argv[1][0])
		fileName = argv[1];

	Common::DumpFile file;
	if (!file.open(Common::Path(fileName))) {
		debugPrintf("Unable to create file '%s' for resource dir...\n", fileName.c_str());
		return true;
	}

	RegExp regExp(10);
	regExp.compile(".");

	Common::Array<Common::String> names;
	barnFileMgr->collectResourceNames(&names, &regExp);
	Common::sort(names.begin(), names.end(), lessIgnoreCase);

	bool failed = false;
	for (uint i = 0; i < names.size() && !failed; i++) {
		if (file.write(names[i].c_str(), names[i].size()) != names[i].size() || file.write("\r\n", 2) != 2)
			failed = true;
	}

	file.close();

	if (failed)
		debugPrintf("Unable to write to file '%s' for resource dir...\n", fileName.c_str());
	else
		debugPrintf("Wrote %u resource names to '%s'\n", names.size(), fileName.c_str());

	return true;
}

bool Gk3Debugger::cmdShowImage(int argc, const char **argv) {
	if (argc < 2) {
		debugPrintf("Usage: showimage <resource name>\n");
		return true;
	}

	GSurface *screen = g_engine->getBackBufferSurface();
	if (!screen) {
		debugPrintf("The display is not set up\n");
		return true;
	}

	Common::String name = argv[1];
	if (name.hasSuffixIgnoreCase(".bmp"))
		name = name.substr(0, name.size() - 4);

	Common::String fileName = name + ".bmp";
	if (!g_engine->getFileMgr()->fileExists(fileName.c_str())) {
		debugPrintf("Resource '%s' not found\n", fileName.c_str());
		return true;
	}

	GSurface image(false);

	image.loadBitmap(name.c_str(), 0, 0, 2);
	screen->fillRect(0, nullptr, nullptr);
	screen->blit(&image, 0, 0, nullptr, nullptr);
	debugPrintf("Showing '%s' (%dx%d)\n", fileName.c_str(), image.getWidth(), image.getHeight());
	return false;
}

} // End of namespace Gk3

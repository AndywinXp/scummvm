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
#include "gk3/console.h"
#include "gk3/resources/barn_file_mgr.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/path_file_mgr.h"
#include "common/archive.h"
#include "common/config-manager.h"
#include "common/events.h"
#include "common/fs.h"
#include "common/path.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "engines/util.h"
#include "graphics/framelimiter.h"
#include "graphics/pixelformat.h"

namespace Gk3 {

Gk3Engine *g_engine;

Gk3Engine::Gk3Engine(OSystem *syst, const ADGameDescription *gameDesc) : Engine(syst),
	_gameDescription(gameDesc), _customPathMgr(nullptr), _barnFileMgr(nullptr), _defaultPathMgr(nullptr) {
	g_engine = this;
	_fileMgr = new FileMgr();
}

Gk3Engine::~Gk3Engine() {
	delete _defaultPathMgr;
	delete _barnFileMgr;
	delete _customPathMgr;
	delete _fileMgr;
}

Common::String Gk3Engine::getGameId() const {
	return _gameDescription->gameId;
}

void Gk3Engine::appendToSemicolonList(Common::String *list, const Common::String &item) {
	if (!item.empty()) {
		if (!list->empty())
			*list += prependCharToString(';', item);
		else
			*list = item;
	}
}

void Gk3Engine::prependToSemicolonList(Common::String *list, const Common::String &item) {
	if (!item.empty()) {
		if (!list->empty())
			*list = item + ";" + *list;
		else
			*list = item;
	}
}

Common::String Gk3Engine::prependCharToString(char character, const Common::String &text) {
	Common::String result;
	result += character;
	result += text;
	return result;
}

bool Gk3Engine::copyStringTruncating(char *destination, const char *source, int size, uint length) {
	if (size <= 0) {
		warning("Gk3Engine::copyStringTruncating(): invalid buffer size %d", size);
		return false;
	}

	if (length == (uint)-1)
		length = (uint)strlen(source);

	if ((int)length + 1 <= size) {
		memcpy(destination, source, length + 1);
		return true;
	}

	memcpy(destination, source, size - 1);
	destination[size - 1] = 0;
	return false;
}

bool Gk3Engine::copyStringToBuffer(char *destination, const Common::String &text, int size) {
	return copyStringTruncating(destination, text.c_str(), size, text.size());
}

bool Gk3Engine::stringToFourCC(const char *text, uint32 *value, bool exactLength) {
	uint length = (uint)strlen(text);
	if (length == 0 || length > 4 || (exactLength && length != 4))
		return false;

	for (uint i = 0; i < length; i++) {
		uint shift = 8 * (length - 1 - i);
		*value = (*value & ~(0xFFu << shift)) | ((uint32)(byte)text[i] << shift);
	}

	return true;
}

void Gk3Engine::errorBox(const Common::String &text) {
	warning("%s", text.c_str());
	GUIErrorMessage(text);
}

bool Gk3Engine::showInvalidPathsError(const Common::String &paths) {
	if (paths.empty())
		return false;

	Common::String list = paths;
	for (uint i = 0; i < list.size(); i++) {
		if (list[i] == ';')
			list.setChar('\n', i);
	}

	errorBox("The following resource paths are invalid:\n\n" + list + "\n");
	return true;
}

void Gk3Engine::initResourceManagers() {
	Common::FSNode gameDirectory(ConfMan.getPath("path"));
	Common::String gameDirectoryPath = gameDirectory.getPath().toString();
	if (gameDirectoryPath.size() > 1 && gameDirectoryPath.lastChar() == '/')
		gameDirectoryPath.deleteLastChar();

	Common::String invalidPaths;
	Common::String customPaths;
	appendToSemicolonList(&customPaths, "#" + gameDirectoryPath);
	appendToSemicolonList(&customPaths, "#" + gameDirectoryPath);

	if (ConfMan.hasKey("extrapath")) {
		Common::FSNode extraDirectory(ConfMan.getPath("extrapath"));
		Common::String extraPath = extraDirectory.getPath().toString();
		if (extraPath.size() > 1 && extraPath.lastChar() == '/')
			extraPath.deleteLastChar();

		appendToSemicolonList(&customPaths, "#" + extraPath);
	}

	_customPathMgr = new PathFileMgr();
	_fileMgr->appendManager(_customPathMgr);
	appendToSemicolonList(&invalidPaths, _customPathMgr->addCustomPaths(customPaths));
	_customPathMgr->reset();

	bool fastSpinDown = false;
	_barnFileMgr = new BarnFileMgr(fastSpinDown);
	_fileMgr->appendManager(_barnFileMgr);

	Common::String barnPaths = gameDirectoryPath + "\\*;" + gameDirectoryPath;
	appendToSemicolonList(&invalidPaths, _barnFileMgr->addDirectoryFiles(barnPaths, -1));
	_barnFileMgr->rescanBarns();

	bool barnError = false;
	Common::String missingBarn;
	if (!_barnFileMgr->verifyAllBarns(&missingBarn)) {
		errorBox("Some resource files could not be found, which prevents Gabriel Knight 3 from running.\n\nCopy this barn to hard drive: " + missingBarn);
		barnError = true;
	}

	uint32 coreId = 0;
	stringToFourCC("CORE", &coreId, false);
	bool allowNetPath = !_barnFileMgr->hasBarnFiles();
	if (!_barnFileMgr->isSectionSetUsable((int)coreId) && !allowNetPath && !barnError)
		errorBox("Some resource files could not be found, which prevents Gabriel Knight 3 from running.\n\n(Cannot connect to CORE barn)");

	Common::String defaultPaths = gameDirectoryPath;
	appendToSemicolonList(&defaultPaths, gameDirectoryPath);
	appendToSemicolonList(&defaultPaths, barnPaths);

	_defaultPathMgr = new PathFileMgr();
	_fileMgr->appendManager(_defaultPathMgr);
	appendToSemicolonList(&invalidPaths, _defaultPathMgr->addDefaultPaths(defaultPaths));
	_defaultPathMgr->reset();

	showInvalidPathsError(invalidPaths);

	if (!_fileMgr->fileExists("c_point.cur") && !_fileMgr->fileExists("c_point.bmp"))
		errorBox("Some resource files could not be found, which prevents Gabriel Knight 3 from running.\n\nCannot find startup resources!");

	SearchMan.addSubDirectoryMatching(gameDirectory, "Data");
}

Common::Error Gk3Engine::run() {
	Graphics::PixelFormat format(2, 5, 6, 5, 0, 11, 5, 0, 0);
	initGraphics(640, 480, &format);

	initResourceManagers();

	setDebugger(new Console());

	Common::Event e;
	Graphics::FrameLimiter limiter(g_system, 60);

	while (!shouldQuit()) {
		while (g_system->getEventManager()->pollEvent(e)) {
		}

		limiter.delayBeforeSwap();
		g_system->updateScreen();
		limiter.startFrame();
	}

	return Common::kNoError;
}

} // End of namespace Gk3

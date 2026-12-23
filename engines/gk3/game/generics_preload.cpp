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
#include "gk3/game/action_mgr.h"
#include "gk3/game/anim_prop.h"
#include "gk3/game/auto_script.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/interface/app.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/file_view_holder.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

static const Generics::PreloadHandlerEntry kPreloadHandlerTable[20] = {
	{ ".act", Generics::preloadTouch },
	{ ".anm", Generics::preloadAnm },
	{ ".avi", Generics::preloadNothing },
	{ ".avi", Generics::preloadNothing },
	{ ".bik", Generics::preloadNothing },
	{ ".bmp", Generics::preloadWhole },
	{ ".brn", Generics::preloadNothing },
	{ ".bsp", Generics::preloadWhole },
	{ ".cfg", Generics::preloadWhole },
	{ ".gas", Generics::preloadGas },
	{ ".gk3", Generics::preloadWhole },
	{ ".mod", Generics::preloadModel },
	{ ".mom", Generics::preloadMom },
	{ ".mov", Generics::preloadNothing },
	{ ".mul", Generics::preloadMul },
	{ ".scn", Generics::preloadScene },
	{ ".shp", Generics::preloadSheep },
	{ ".stk", Generics::preloadWhole },
	{ ".wav", Generics::preloadTouch },
	{ ".yak", Generics::preloadYak }
};

int Generics::preloadAnimation(const Common::String &name, int factoryId) {
	g_engine->loadAnimHandle(name.c_str(), factoryId, 1);
	return 0;
}

int Generics::preloadAnm(const Common::String &name, const Common::String &extension, const char *sheepFunction) {
	return preloadAnimation(name, -1);
}

int Generics::preloadModel(const Common::String &name, const Common::String &extension, const char *sheepFunction) {
	g_engine->findOrCreateModelHandle(name.c_str(), -1, 1);
	return 0;
}

int Generics::preloadMom(const Common::String &name, const Common::String &extension, const char *sheepFunction) {
	return preloadAnimation(name, 1);
}

int Generics::preloadMul(const Common::String &name, const Common::String &extension, const char *sheepFunction) {
	g_engine->loadTexture(name.c_str(), 1, 1, 2);
	return 0;
}

int Generics::preloadScene(const Common::String &name, const Common::String &extension, const char *sheepFunction) {
	g_engine->loadScene(name.c_str(), nullptr, 1);
	return 0;
}

int Generics::preloadSheep(const Common::String &name, const Common::String &extension, const char *sheepFunction) {
	int result = 1;
	int sheep = Gk3Engine::loadSheepFile(name.c_str());
	if (sheep != FlagMgr::kInvalidSheepHandle) {
		SheepEngine *sheepEngine = g_engine->getApp()->getSheepEngine();
		if (!*sheepFunction || sheepEngine->preloadFunction(sheep, sheepFunction))
			return 0;

		Common::String function = sheepFunction;
		if (function.empty())
			function = "<default>";

		if (Gk3Engine::isDeveloperMode()) {
			if (sheepEngine->hasFunction((uint16)sheep, sheepFunction))
				warning("Generics::preloadSheep(): unable to execute sheep function '%s' in file '%s.shp' because there were one or more errors given by the sheep engine while attempting to run it", function.c_str(), name.c_str());
			else
				warning("Generics::preloadSheep(): there is no sheep function '%s' in file '%s.shp'", function.c_str(), name.c_str());
		}
	}

	return result;
}

int Generics::preloadYak(const Common::String &name, const Common::String &extension, const char *sheepFunction) {
	return preloadAnimation(name, 2);
}

int Generics::preloadGas(const Common::String &name, const Common::String &extension, const char *sheepFunction) {
	int result = 1;
	AutoScript script(static_cast<AnimProp *>(nullptr));
	Common::String fileName = name + extension;
	if (script.loadScript(fileName.c_str(), 0))
		result = 0;

	return result;
}

int Generics::readFileForPreload(const Common::String &fileName, int32 size) {
	int result = 1;
	FileMgr *fileMgr = g_engine->getFileMgr();
	int handleSlot = 0;
	int fileHandle = *fileMgr->open(&handleSlot, fileName.c_str(), 1);
	if (fileHandle) {
		FileViewHolder view;
		view.createView(fileHandle, 0, -1);

		if (view.getViewHandle()) {
			int32 count = size;
			if (count == -1)
				count = fileMgr->getViewSize(view.getViewHandle());

			if (count > 0x80000)
				count = 0x80000;

			if (fileMgr->touchViewPages(view.getViewHandle(), 0, count) != -1)
				result = 0;
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("Generics::readFileForPreload(): cannot access file '%s' for preloading", fileName.c_str());
		}

		if (view.getViewHandle())
			view.release();

		fileMgr->close(fileHandle);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::readFileForPreload(): cannot load file '%s' for preloading", fileName.c_str());
	}

	return result;
}

int Generics::preloadTouch(const Common::String &name, const Common::String &extension, const char *sheepFunction) {
	return readFileForPreload(name + extension, 1);
}

int Generics::preloadWhole(const Common::String &name, const Common::String &extension, const char *sheepFunction) {
	return readFileForPreload(name + extension, -1);
}

int Generics::preloadNothing(const Common::String &name, const Common::String &extension, const char *sheepFunction) {
	return 0;
}

bool Generics::isPreloadEntryLess(const PreloadHandlerEntry &entry, const char *key) {
	return scumm_stricmp(entry.extension, key) < 0;
}

bool Generics::isPreloadKeyLess(const char *key, const PreloadHandlerEntry &entry) {
	return scumm_stricmp(key, entry.extension) < 0;
}

bool Generics::isPreloadEntryLess(const PreloadHandlerEntry &first, const PreloadHandlerEntry &second) {
	return isPreloadEntryLess(first, second.extension);
}

const Generics::PreloadHandlerEntry *Generics::findPreloadHandlerEntry(const PreloadHandlerEntry *first, const PreloadHandlerEntry *last, const char *key) {
	int32 count = (int32)(last - first);
	while (count > 0) {
		int32 half = count / 2;
		const PreloadHandlerEntry *middle = first + half;
		if (isPreloadEntryLess(*middle, key)) {
			first = middle + 1;
			count -= half + 1;
		} else {
			count = half;
		}
	}

	if (first == last)
		return last;

	if (isPreloadKeyLess(key, *first))
		return last;

	return first;
}

const Generics::PreloadHandlerEntry *Generics::findPreloadHandler(const char *key) {
	const PreloadHandlerEntry *end = kPreloadHandlerTable + 20;
	const PreloadHandlerEntry *entry = findPreloadHandlerEntry(kPreloadHandlerTable, end, key);
	if (entry != end)
		return entry;

	return nullptr;
}

int Generics::preloadFile(const char *path, const char *sheepFunction) {
	int result = 1;

	if (g_engine->getFileMgr()->fileExists(path)) {
		Common::String fullPath = path;
		Common::String fileName = fullPath;
		uint32 separator = fullPath.findLastOf('\\');
		if (separator == Common::String::npos)
			separator = fullPath.findLastOf(':');

		if (separator != Common::String::npos)
			fileName = fullPath.substr(separator + 1);

		Common::String name = fileName;
		Common::String extension;
		uint32 dot = fileName.findLastOf('.');
		if (dot != Common::String::npos) {
			name = fileName.substr(0, dot);
			extension = fileName.substr(dot + 1);
		}

		Common::String key = "." + extension;
		PreloadHandler handler = preloadTouch;
		const PreloadHandlerEntry *entry = findPreloadHandler(key.c_str());
		if (entry)
			handler = entry->handler;

		result = handler(name, key, sheepFunction);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::preloadFile(): cannot preload file '%s' - can't find it", path);
	}

	return result;
}

int Generics::preloadSheepFile(const char *name) {
	int result = 1;
	int sheep = Gk3Engine::loadSheepFile(name);
	if (sheep != FlagMgr::kInvalidSheepHandle) {
		SheepEngine *sheepEngine = g_engine->getApp()->getSheepEngine();
		result = 0;
		int32 functionCount = sheepEngine->getFunctionCount((uint16)sheep);
		for (int32 i = 0; i < functionCount; i++) {
			const char *functionName = sheepEngine->getFunctionName((uint16)sheep, i);
			if (!sheepEngine->preloadFunction(sheep, functionName))
				result = 1;
		}
	}

	return result;
}

int Generics::preloadNVC(const char *noun, const char *verb, const char *caseName) {
	int result = 1;

	if (Gk3Engine::hasActionMgr()) {
		int nounId = Gk3Engine::getNounByName(noun);
		if (nounId) {
			int verbId = Gk3Engine::getVerbByName(verb);
			if (verbId) {
				int caseId = Gk3Engine::getCaseByName(caseName);
				if (caseId)
					return g_engine->getApp()->getActionMgr()->precompileAction(nounId, verbId, caseId) == 0;
			}
		}
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::preloadNVC(): ActionMgr does not exist! Cannot preload NVC");
	}

	return result;
}

int Generics::preloadSheepFunction(const char *file, const char *function) {
	Common::String path = file;
	uint32 extensionLength = 4;
	if (path.size() < extensionLength || scumm_stricmp(path.substr(path.size() - extensionLength).c_str(), ".shp") != 0)
		path += ".shp";

	Common::String name;

	if (*function) {
		name = function;
		if (name.lastChar() != '$')
			name += '$';
	}

	return preloadFile(path.c_str(), name.c_str());
}

} // End of namespace Gk3

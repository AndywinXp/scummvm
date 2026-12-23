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
#include "gk3/sheep/sheep_call.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sheep/sheep_value.h"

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

int Generics::callBlink(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->blink(call->preload, call->args[0].stringValue, "");
}

int Generics::callBlinkX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->blink(call->preload, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callChangeShoes(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->changeShoes(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callClearMood(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearMood(call->args[0].stringValue);
}

int Generics::callClearRegion(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearRegion(call->wait, call->args[0].stringValue, call->args[1].intValue, call->args[2].floatValue, call->args[3].stringValue);
}

int Generics::callActionWaitClearRegion(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->actionWaitClearRegion(call->wait, call->args[0].stringValue, call->args[1].intValue, call->args[2].floatValue, call->args[3].stringValue);
}

int Generics::callHandsOffWalker(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->handsOffWalker(call->wait, call->args[0].stringValue);
}

int Generics::callSetBoundaryMap(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setBoundaryMap(call->args[0].stringValue, call->args[1].floatValue, call->args[2].floatValue, call->args[3].floatValue, call->args[4].floatValue);
}

int Generics::callClownShoes(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setClownShoes(call->args[0].stringValue, 1);
}

int Generics::callDisableEyeJitter(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->disableEyeJitter(call->args[0].stringValue);
}

int Generics::callDumpActor(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpActor(call->args[0].stringValue);
}

int Generics::callDumpActorPosition(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpActorPosition(call->args[0].stringValue);
}

int Generics::callEnableEyeJitter(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->enableEyeJitter(call->args[0].stringValue);
}

int Generics::callExpression(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->expression(call->preload, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callEyeJitter(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->eyeJitter(call->args[0].stringValue);
}

int Generics::callGetEgoCurrentLocationCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getEgoCurrentLocationCount(&call->result->intValue);
}

int Generics::callGetEgoLocationCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getEgoLocationCount(&call->result->intValue, call->args[0].stringValue);
}

int Generics::callGetEgoName(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getEgoName(&call->result->stringValue);
}

int Generics::callGetIndexedPosition(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getIndexedPosition(&call->result->stringValue, call->args[0].intValue);
}

int Generics::callGetPositionCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getPositionCount(&call->result->intValue);
}

int Generics::callGlance(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->glance(call->wait, call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue);
}

int Generics::callGlanceX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->glanceX(call->wait, call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue, call->args[4].intValue, call->args[5].intValue);
}

int Generics::callInitEgoPosition(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->initEgoPosition(call->args[0].stringValue);
}

int Generics::callIsActorAtLocation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isActorAtLocation(&call->result->intValue, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callIsActorNear(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isActorNear(call->preload, &call->result->intValue, call->args[0].stringValue, call->args[1].stringValue, call->args[2].floatValue, 0);
}

int Generics::callIsCurrentEgo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isCurrentEgo(&call->result->intValue, call->args[0].stringValue);
}

int Generics::callIsWalkingActorNear(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isActorNear(call->preload, &call->result->intValue, call->args[0].stringValue, call->args[1].stringValue, call->args[2].floatValue, 1);
}

int Generics::callLookitActor(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitActor(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 0);
}

int Generics::callLookitActorQuick(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitActor(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 1);
}

int Generics::callLookitCameraAngle(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitCameraAngle(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 0);
}

int Generics::callLookitCancel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitCancel(call->args[0].stringValue);
}

int Generics::callLookitLock(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitLock(call->args[0].stringValue, call->args[1].stringValue, call->args[2].floatValue);
}

int Generics::callLookitModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitModel(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 0);
}

int Generics::callLookitModelQuick(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitModel(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 1);
}

int Generics::callLookitModelX(SheepCall *call) {
	const char *componentsSpec = "U";
	float durationSec = 0.0f;

	if (call->argCount > 7) {
		componentsSpec = call->args[7].stringValue;
		durationSec = call->args[8].floatValue;
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::callLookitModelX(): the command takes 7 arguments but reads 9; componentsSpec and durationSec are not set by the script");
	}

	return g_engine->getApp()->getGenerics()->lookitModelX(call->args[0].stringValue, call->args[1].stringValue, call->args[2].intValue, call->args[3].stringValue, call->args[4].floatValue, call->args[5].floatValue, call->args[6].floatValue, componentsSpec, durationSec, 0);
}

int Generics::callLookitModelQuickX(SheepCall *call) {
	const char *componentsSpec = "U";
	float durationSec = 0.0f;

	if (call->argCount > 7) {
		componentsSpec = call->args[7].stringValue;
		durationSec = call->args[8].floatValue;
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::callLookitModelQuickX(): the command takes 7 arguments but reads 9; componentsSpec and durationSec are not set by the script");
	}

	return g_engine->getApp()->getGenerics()->lookitModelX(call->args[0].stringValue, call->args[1].stringValue, call->args[2].intValue, call->args[3].stringValue, call->args[4].floatValue, call->args[5].floatValue, call->args[6].floatValue, componentsSpec, durationSec, 1);
}

int Generics::callLookitMouse(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitMouse(call->args[0].stringValue, call->args[1].stringValue, call->args[2].floatValue, 0);
}

int Generics::callLookitNoun(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitNoun(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 0);
}

int Generics::callLookitNounQuick(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitNoun(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 1);
}

int Generics::callLookitPlayer(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitPlayer(call->args[0].stringValue, call->args[1].stringValue, call->args[2].floatValue, 0);
}

int Generics::callLookitPoint(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitPoint(call->args[0].stringValue, call->args[1].floatValue, call->args[2].floatValue, call->args[3].floatValue, call->args[4].stringValue, call->args[5].floatValue, 0);
}

int Generics::callLookitSceneModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitSceneModel(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 0);
}

int Generics::callLookitSceneModelQuick(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitSceneModel(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 1);
}

int Generics::callLookitUnlock(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitUnlock(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callNormalShoes(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setClownShoes(call->args[0].stringValue, 0);
}

int Generics::callSetActorLocation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setActorLocation(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callSetActorOnMap(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setActorOnMap(call->args[0].stringValue, call->args[1].intValue);
}

int Generics::callIsActorOnMap(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isActorOnMap(&call->result->intValue, call->args[0].stringValue);
}

int Generics::callSetActorOffstage(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setActorOffstage(call->args[0].stringValue);
}

int Generics::callIsActorOffstage(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isActorOffstage(&call->result->intValue, call->args[0].stringValue);
}

int Generics::callSetActorPosition(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setActorPosition(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callSetEgo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setEgo(call->args[0].stringValue);
}

int Generics::callSetEgoLocationCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setEgoLocationCount(call->args[0].stringValue, call->args[1].intValue);
}

int Generics::callSetEyeOffsets(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setEyeOffsets(call->args[0].stringValue, call->args[1].floatValue, call->args[2].floatValue, call->args[3].floatValue, call->args[4].floatValue);
}

int Generics::callSetIdleGAS(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setIdleGAS(call->preload, call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callSetListenGAS(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setListenGAS(call->preload, call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callSetMood(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setMood(call->preload, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callSetNextEgo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setNextEgo();
}

int Generics::callSetPrevEgo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setPrevEgo();
}

int Generics::callSetTalkGAS(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setTalkGAS(call->preload, call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callSetWalkAnim(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setWalkAnim(call->preload, call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].stringValue, call->args[4].stringValue);
}

int Generics::callStartIdleFidget(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startIdleFidget(call->wait, call->args[0].stringValue);
}

int Generics::callStartListenFidget(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startListenFidget(call->wait, call->args[0].stringValue);
}

int Generics::callStartTalkFidget(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startTalkFidget(call->wait, call->args[0].stringValue);
}

int Generics::callStopFidget(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopFidget(call->wait, call->args[0].stringValue);
}

int Generics::callTurnHead(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->turnHead(call->wait, call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue);
}

int Generics::callTurnToModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->turnToModel(call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callWalkerBoundaryBlockModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setWalkerBoundaryModelBlocked(call->args[0].stringValue, 1);
}

int Generics::callWalkerBoundaryUnblockModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setWalkerBoundaryModelBlocked(call->args[0].stringValue, 0);
}

int Generics::callWalkerBoundaryBlockRegion(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setWalkerBoundaryRegionBlocked(call->args[0].intValue, call->args[1].intValue, 1);
}

int Generics::callWalkerBoundaryUnblockRegion(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setWalkerBoundaryRegionBlocked(call->args[0].intValue, call->args[1].intValue, 0);
}

int Generics::callWalkNear(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->walkNear(call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callWalkNearModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->walkNearModel(call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callWalkTo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->walkTo(call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callWalkToAnimation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->walkToAnimation(call->preload, call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callWalkToSeeModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->walkToSeeModel(call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callWalkToXZ(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->walkToXZ(call->wait, call->args[0].stringValue, call->args[1].floatValue, call->args[2].floatValue);
}

int Generics::callWasEgoEverInLocation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->wasEgoEverInLocation(&call->result->intValue, call->args[0].stringValue);
}

int Generics::callAddCaptionDefault(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addCaptionDefault(call->args[0].stringValue);
}

int Generics::callAddCaptionEgo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addCaptionEgo(call->args[0].stringValue);
}

int Generics::callAddCaptionVoiceOver(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addCaptionVoiceOver(call->args[0].stringValue);
}

int Generics::callAnimEvent(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->animEvent(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callClearCaptionText(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearCaptionText();
}

int Generics::callContinueDialogue(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->continueDialogue(call->preload, call->wait, call->args[0].intValue, 1);
}

int Generics::callContinueDialogueNoFidgets(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->continueDialogue(call->preload, call->wait, call->args[0].intValue, 0);
}

int Generics::callDisableInterpolation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setInterpolationEnabled(0);
}

int Generics::callDumpAnimator(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpAnimator();
}

int Generics::callEnableInterpolation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setInterpolationEnabled(1);
}

int Generics::callEndConversation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->endConversation(call->wait);
}

int Generics::callLoopAnimation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startAnimationCommon(call->preload, nullptr, -1, 1, 0, call->args[0].stringValue);
}

int Generics::callSetConversation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setConversation(call->wait, call->args[0].stringValue);
}

int Generics::callStartAnimation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startAnimationCommon(call->preload, call->wait, -1, 0, 0, call->args[0].stringValue);
}

int Generics::callStartDialogue(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startDialogue(call->preload, call->wait, call->args[0].stringValue, call->args[1].intValue, 1);
}

int Generics::callStartDialogueNoFidgets(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startDialogue(call->preload, call->wait, call->args[0].stringValue, call->args[1].intValue, 0);
}

int Generics::callStartMom(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startMom(call->preload, call->wait, call->args[0].stringValue);
}

int Generics::callStartMorphAnimation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startMorphAnimation(call->preload, call->wait, call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue);
}

int Generics::callStartMoveAnimation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startAnimationCommon(call->preload, call->wait, -1, 0, 1, call->args[0].stringValue);
}

int Generics::callStartVoiceOver(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startVoiceOver(call->preload, call->wait, call->args[0].stringValue, call->args[1].intValue);
}

int Generics::callStartYak(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startYak(call->preload, call->wait, call->args[0].stringValue);
}

int Generics::callStopAllAnimations(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopAllAnimations();
}

int Generics::callStopAllMorphAnimations(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopAllMorphAnimations();
}

int Generics::callStopAnimation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopAnimation(call->args[0].stringValue);
}

int Generics::callStopMorphAnimation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopMorphAnimation(call->args[0].stringValue);
}

int Generics::callAddPath(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addPath(call->args[0].stringValue);
}

int Generics::callDoesSidneyFileExist(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->doesSidneyFileExist(&call->result->intValue, call->args[0].stringValue);
}

int Generics::callDumpBuildInfo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpBuildInfo();
}

int Generics::callDumpDriverInfo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpDriverInfo();
}

int Generics::callDumpLayerStack(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpLayerStack();
}

int Generics::callEdit(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->edit(call->args[0].stringValue);
}

int Generics::callExtract(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->extract(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callExtractResourceDir(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->extractResourceDir(call->args[0].stringValue);
}

int Generics::callForceQuitGame(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->forceQuitGame();
}

int Generics::callFullReset(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->fullReset();
}

int Generics::callFullScanPaths(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->fullScanPaths();
}

int Generics::callHideDeathLayer(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setDeathLayerShown(0);
}

int Generics::callInitMainGame(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->initMainGame();
}

int Generics::callLoadGame(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->loadGame(call->args[0].stringValue);
}

int Generics::callNeedDiscResources(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->needDiscResources(call->args[0].intValue);
}

int Generics::callOpen(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->open(call->args[0].stringValue);
}

int Generics::callQuitGame(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->quitGame();
}

int Generics::callRefreshScreen(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->refreshScreen();
}

int Generics::callRescanPaths(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->rescanPaths();
}

int Generics::callRestartGK3(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->restartGK3();
}

int Generics::callSaveGame(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->saveGame(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callSaveGameBinary(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->saveGameBinary(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callSaveGameText(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->saveGameText(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callScreenShot(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->screenShot(0);
}

int Generics::callScreenShotFront(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->screenShot(1);
}

int Generics::callScreenShotFrontX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->screenShotX(1, call->args[0].stringValue);
}

int Generics::callScreenShotX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->screenShotX(0, call->args[0].stringValue);
}

int Generics::callShowBinocs(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->showBinocs();
}

int Generics::callShowDeathLayer(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setDeathLayerShown(1);
}

int Generics::callShowDrivingInterface(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->showDrivingInterface();
}

int Generics::callShowSidney(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->showSidney();
}

int Generics::callStartGame(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startGame();
}

int Generics::callTitleScreen(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->titleScreen();
}

int Generics::callFinishedScreen(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->finishedScreen();
}

int Generics::callVerifyActions(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->verifyActions();
}

int Generics::callVerifyBarns(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->verifyBarns();
}

int Generics::callVerifySaveGame(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->verifySaveGame(call->args[0].stringValue);
}

int Generics::callCameraBoundaryBlockModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraBoundaryModelBlocked(call->args[0].stringValue, 1);
}

int Generics::callCameraBoundaryUnblockModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraBoundaryModelBlocked(call->args[0].stringValue, 0);
}

int Generics::callClearForcedCameraCuts(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearForcedCameraCuts();
}

int Generics::callCutToCameraAngle(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->cutToCameraAngle(call->args[0].stringValue, 0);
}

int Generics::callCutToCameraAngleX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->cutToCameraAngleX(call->args[0].floatValue, call->args[1].floatValue, call->args[2].floatValue, call->args[3].floatValue, call->args[4].floatValue);
}

int Generics::callDefaultInspect(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->defaultInspect(call->wait, call->args[0].stringValue);
}

int Generics::callDisableCameraBoundaries(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->disableCameraBoundaries();
}

int Generics::callInspectModelUsingAngle(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->inspectModelUsingAngle(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callDumpCamera(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpCamera();
}

int Generics::callDumpCameraAngles(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpCameraAngles();
}

int Generics::callEnableCameraBoundaries(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->enableCameraBoundaries();
}

int Generics::callForceCutToCameraAngle(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->cutToCameraAngle(call->args[0].stringValue, 1);
}

int Generics::callGetCameraAngleCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getCameraAngleCount(&call->result->intValue);
}

int Generics::callSetCameraAngleType(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraAngleType(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callGetCameraClipBack(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getCameraClipBack(&call->result->floatValue);
}

int Generics::callGetCameraClipFront(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getCameraClipFront(&call->result->floatValue);
}

int Generics::callGetCameraFOV(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getCameraFOV(&call->result->floatValue);
}

int Generics::callGetIndexedCameraAngle(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getIndexedCameraAngle(&call->result->stringValue, call->args[0].intValue);
}

int Generics::callGlideToCameraAngle(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->glideToCameraAngle(call->wait, call->args[0].stringValue, 0.0f);
}

int Generics::callGlideToCameraAngleX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->glideToCameraAngle(call->wait, call->args[0].stringValue, call->args[1].floatValue);
}

int Generics::callInspectObject(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->inspectObject(call->wait);
}

int Generics::callIsCameraGlideEnabled(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isCameraGlideEnabled(&call->result->intValue);
}

int Generics::callSetCameraClipBack(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraClipBack(call->args[0].floatValue);
}

int Generics::callSetCameraClipFront(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraClipFront(call->args[0].floatValue);
}

int Generics::callSetCameraFOV(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraFOV(call->args[0].floatValue);
}

int Generics::callSetCameraGlide(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraGlide(call->args[0].intValue);
}

int Generics::callClearDefaultDialogueCamera(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearDefaultDialogueCamera();
}

int Generics::callClearDialogueCameras(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearDialogueCameras();
}

int Generics::callSetDefaultDialogueCamera(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setDefaultDialogueCamera(call->args[0].stringValue);
}

int Generics::callSetDialogueCameras(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setDialogueCameras(call->args[0].stringValue);
}

int Generics::callSetForcedCameraCuts(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setForcedCameraCuts(call->args[0].intValue);
}

int Generics::callUnInspect(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unInspect(call->wait);
}

int Generics::callCreateCameraAngleGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->createCameraAngleGizmo(&call->result->stringValue);
}

int Generics::callCreateCameraAngleGizmoX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->createCameraAngleGizmoX(&call->result->stringValue, call->args[0].floatValue, call->args[1].floatValue, call->args[2].floatValue, call->args[3].floatValue, call->args[4].floatValue);
}

int Generics::callCreatePositionGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->createPositionGizmo(&call->result->stringValue);
}

int Generics::callCreatePositionGizmoX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->createPositionGizmoX(&call->result->stringValue, call->args[0].floatValue, call->args[1].floatValue, call->args[2].floatValue);
}

int Generics::callHideCameraAngleGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraAngleGizmoShown(call->args[0].stringValue, 0);
}

int Generics::callHideConstruction(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setConstructionShown(0);
}

int Generics::callHidePositionGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setPositionGizmoShown(call->args[0].stringValue, 0);
}

int Generics::callHideWalkerBoundaryGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setWalkerBoundaryGizmoShown(0);
}

int Generics::callSetSceneViewport(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSceneViewport(call->args[0].intValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue);
}

int Generics::callShowCameraAngleGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraAngleGizmoShown(call->args[0].stringValue, 1);
}

int Generics::callShowConstruction(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setConstructionShown(1);
}

int Generics::callShowPositionGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setPositionGizmoShown(call->args[0].stringValue, 1);
}

int Generics::callShowWalkerBoundaryGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setWalkerBoundaryGizmoShown(1);
}

int Generics::callTextInspectCameraGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->textInspectCameraGizmo(call->args[0].stringValue);
}

int Generics::callTextInspectCameraGizmoX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->textInspectCameraGizmoX(call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue);
}

int Generics::callTextInspectPositionGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->textInspectPositionGizmo(call->args[0].stringValue);
}

int Generics::callTextInspectPositionGizmoX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->textInspectPositionGizmoX(call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue);
}

int Generics::callViewportInspectCameraGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->viewportInspectCameraGizmo(call->args[0].stringValue);
}

int Generics::callViewportInspectCameraGizmoX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->viewportInspectCameraGizmoX(call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue, call->args[4].intValue);
}

int Generics::callAddTemplate(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addTemplate(call->args[0].stringValue, call->args[1].stringValue, call->args[2].intValue);
}

int Generics::callAlias(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->alias(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callBindDebugKey(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->bindDebugKey(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callBlit(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->blit(call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue, call->args[4].floatValue, call->args[5].floatValue);
}

int Generics::callClearConsole(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearConsole();
}

int Generics::callClearConsoleBuffer(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearConsoleBuffer();
}

int Generics::callClearDebugFlag(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearDebugFlag(call->args[0].stringValue);
}

int Generics::callCloseConsole(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setConsoleOpen(0);
}

int Generics::callDumpActionManager(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpActionManager();
}

int Generics::callDumpDebugFlags(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpDebugFlags();
}

int Generics::callDumpFile(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpFile(call->args[0].stringValue);
}

int Generics::callDumpFileMgr(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpFileMgr();
}

int Generics::callDumpFileSysTracker(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpFileSysTracker();
}

int Generics::callDumpRttiClass(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpRttiClass(call->args[0].stringValue);
}

int Generics::callDumpRttiInstance(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpRttiInstance(call->args[0].stringValue, call->args[1].intValue);
}

int Generics::callDumpUIStates(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpUIStates();
}

int Generics::callDumpPathFileMap(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpPathFileMap();
}

int Generics::callDumpUsedPaths(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpUsedPaths();
}

int Generics::callDumpUsedFiles(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpUsedFiles();
}

int Generics::callGetDebugFlag(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getDebugFlag(&call->result->intValue, call->args[0].stringValue);
}

int Generics::callGetTimeMultiplier(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getTimeMultiplier(&call->result->floatValue);
}

int Generics::callInsertConsole(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->insertConsole(call->args[0].stringValue);
}

int Generics::callOpenConsole(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setConsoleOpen(1);
}

int Generics::callPlayCommand(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->playCommand(call->args[0].stringValue);
}

int Generics::callPreload(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->preloadFile(call->args[0].stringValue, "");
}

int Generics::callPreloadEntireSheepFile(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->preloadSheepFile(call->args[0].stringValue);
}

int Generics::callPreloadNVC(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->preloadNVC(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue);
}

int Generics::callPreloadSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->preloadSheepFunction(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallShowFingerprintInterface(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->showFingerprintInterface(call->args[0].stringValue);
}

int Generics::sheepCallSetMemoryLimits(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setMemoryLimits(call->args[0].intValue, call->args[1].intValue, call->args[2].intValue);
}

int Generics::sheepCallDumpLoadedSurfaceObjects(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpLoadedSurfaceObjects();
}

int Generics::sheepCallPlaySheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->playSheep(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallQAReport(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->qaReport();
}

int Generics::sheepCallRemoveTemplate(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->removeTemplate(call->args[0].stringValue);
}

int Generics::sheepCallSetConsole(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setConsole(call->args[0].stringValue);
}

int Generics::sheepCallSetDebugFlag(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setDebugFlag(call->args[0].stringValue);
}

int Generics::sheepCallSetForceNativeLocal(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setForceNativeLocal(call->args[0].intValue);
}

int Generics::sheepCallSetFullReadOnOpen(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setFullReadOnOpen(call->args[0].intValue, call->args[1].intValue);
}

int Generics::sheepCallSetTimeMultiplier(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setTimeMultiplier(call->args[0].floatValue);
}

int Generics::sheepCallToggleConsole(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->toggleConsole();
}

int Generics::sheepCallToggleDebugFlag(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->toggleDebugFlag(call->args[0].stringValue);
}

int Generics::sheepCallUnalias(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unalias(call->args[0].stringValue);
}

int Generics::sheepCallUnbindDebugKey(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unbindDebugKey(call->args[0].stringValue);
}

int Generics::sheepCallUUDecode(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->uuDecode(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue);
}

int Generics::sheepCallCall(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->call(call->preload, call->wait, call->thread, call->args[0].stringValue);
}

int Generics::sheepCallCallDefaultSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->callDefaultSheep(call->preload, call->wait, call->args[0].stringValue);
}

int Generics::sheepCallCallGlobal(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->callGlobal(call->preload, call->wait, call->thread, call->args[0].stringValue);
}

int Generics::sheepCallCallGlobalSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->callGlobalSheep(call->preload, call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallCallIndexedSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->callIndexedSheep(call->preload, call->wait, call->args[0].stringValue, call->args[1].intValue, call->args[2].stringValue);
}

int Generics::sheepCallCallSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->callSheep(call->preload, call->wait, call->args[0].stringValue, call->args[1].stringValue, nullptr);
}

int Generics::sheepCallCompileSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->compileSheep(call->args[0].stringValue);
}

int Generics::sheepCallDisable2xLighting(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->set2xLightingEnabled(0);
}

int Generics::sheepCallDisableCinematics(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCinematicsEnabled(0);
}

int Generics::sheepCallDisableIncrementalRendering(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setIncrementalRenderingEnabled(0);
}

int Generics::sheepCallDisableSheepCaching(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSheepCachingEnabled(0);
}

int Generics::sheepCallDumpActiveSheepObjects(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpActiveSheepObjects();
}

int Generics::sheepCallDumpActiveSheepThreads(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpActiveSheepThreads();
}

int Generics::sheepCallDumpCommands(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpCommands();
}

int Generics::sheepCallDumpRawSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpRawSheep(call->args[0].stringValue);
}

int Generics::sheepCallDumpSheepEngine(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpSheepEngine();
}

int Generics::sheepCallEnable2xLighting(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->set2xLightingEnabled(1);
}

int Generics::sheepCallEnableCinematics(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCinematicsEnabled(1);
}

int Generics::sheepCallEnableIncrementalRendering(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setIncrementalRenderingEnabled(1);
}

int Generics::sheepCallEnableSheepCaching(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSheepCachingEnabled(1);
}

int Generics::sheepCallExecCommand(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->execCommand(call->preload, call->wait, call->args[0].stringValue);
}

int Generics::sheepCallFindCommand(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->findCommand(call->args[0].stringValue);
}

int Generics::sheepCallFindHelp(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->findHelp(call->args[0].stringValue);
}

int Generics::sheepCallGetGamma(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getGamma(&call->result->floatValue);
}

int Generics::sheepCallGetLight2xMax(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getLight2xMax(&call->result->floatValue);
}

int Generics::sheepCallHelpCommand(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->helpCommand(call->args[0].stringValue);
}

int Generics::sheepCallHelpConsole(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->helpConsole();
}

int Generics::sheepCallNukeAllSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->nukeAllSheep();
}

int Generics::sheepCallNukeSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->nukeSheep(call->args[0].stringValue);
}

int Generics::sheepCallSaveSprite(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->saveSprite(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallSaveTexture(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->saveTexture(call->args[0].stringValue, 0, call->args[1].stringValue);
}

int Generics::sheepCallSaveTextureX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->saveTexture(call->args[0].stringValue, call->args[1].intValue, call->args[2].stringValue);
}

int Generics::sheepCallSetGamma(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setGamma(call->args[0].floatValue, false, true);
}

int Generics::sheepCallSetLight2xMax(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setLight2xMax(call->args[0].floatValue);
}

int Generics::sheepCallSetMipMapLodBias(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setMipMapLodBias(call->args[0].floatValue);
}

int Generics::sheepCallSetModelAutoSmoothing(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelAutoSmoothing(call->args[0].intValue != 0);
}

int Generics::sheepCallSetModelShadeMode(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelShadeMode(call->args[0].stringValue);
}

int Generics::sheepCallSetRenderFlat(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setRenderFlat();
}

int Generics::sheepCallSetRenderFull(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setRenderFull();
}

int Generics::sheepCallSetRenderShaded(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setRenderShaded();
}

int Generics::sheepCallSetRenderWireframe(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setRenderWireframe();
}

int Generics::sheepCallSetRenderWireframeNoFill(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setRenderWireframeNoFill();
}

int Generics::sheepCallSetSceneShadeMode(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSceneShadeMode(call->args[0].stringValue);
}

int Generics::sheepCallSetShadowTypeNone(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setShadowTypeNone();
}

int Generics::sheepCallSetShadowTypeBlobby(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setShadowTypeBlobby();
}

int Generics::sheepCallSetShadowTypeModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setShadowTypeModel();
}

int Generics::sheepCallSetSurfaceHigh(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSurfaceQuality(2);
}

int Generics::sheepCallSetSurfaceLow(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSurfaceQuality(0);
}

int Generics::sheepCallSetSurfaceNormal(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSurfaceQuality(1);
}

int Generics::sheepCallSetTimerMs(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setTimerMs(call->wait, call->thread, call->args[0].intValue);
}

int Generics::sheepCallSetTimerSeconds(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setTimerSeconds(call->wait, call->thread, call->args[0].floatValue);
}

int Generics::sheepCallUnloadAll(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadAll();
}

int Generics::sheepCallUnloadAllAnimations(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadAllAnimations();
}

int Generics::sheepCallUnloadAllModels(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadAllModels();
}

int Generics::sheepCallUnloadAllScenes(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadAllScenes();
}

int Generics::sheepCallUnloadAllSounds(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadAllSounds();
}

int Generics::sheepCallUnloadAllSprites(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadAllSprites();
}

int Generics::sheepCallUnloadAllTextures(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadAllTextures();
}

int Generics::sheepCallUnloadAnimation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadAnimation(call->args[0].stringValue);
}

int Generics::sheepCallUnloadModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadModel(call->args[0].stringValue);
}

int Generics::sheepCallUnloadScene(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadScene(call->args[0].stringValue);
}

int Generics::sheepCallUnloadSound(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadSound(call->args[0].stringValue);
}

int Generics::sheepCallUnloadSprite(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadSprite(call->args[0].stringValue);
}

int Generics::sheepCallUnloadTexture(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadTexture(call->args[0].stringValue);
}

int Generics::sheepCallAddCaseLogic(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addCaseLogic(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallChangeScore(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->changeScore(call->args[0].stringValue);
}

int Generics::sheepCallCheckCase(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->checkCase(&call->result->intValue, call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue);
}

int Generics::sheepCallClearFlag(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearFlag(call->args[0].stringValue);
}

int Generics::sheepCallCommitCaseLogic(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->commitCaseLogic();
}

int Generics::sheepCallDumpCaseCode(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpCaseCode();
}

int Generics::sheepCallDumpFlags(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpFlags();
}

int Generics::sheepCallDumpNouns(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpNouns();
}

int Generics::sheepCallExecNounVerbFiles(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->execNounVerbFiles(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallGetChatCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getChatCount(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallGetChatCountInt(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getChatCountInt(&call->result->intValue, call->args[0].intValue);
}

int Generics::sheepCallGetFlag(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getFlag(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallGetFlagInt(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getFlagInt(&call->result->intValue, call->args[0].intValue);
}

int Generics::sheepCallGetGameVariableInt(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getGameVariableInt(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallGetNounVerbCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getNounVerbCount(&call->result->intValue, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallGetNounVerbCountInt(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getNounVerbCountInt(&call->result->intValue, call->args[0].intValue, call->args[1].intValue);
}

int Generics::sheepCallGetScore(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getScore(&call->result->intValue);
}

int Generics::sheepCallGetTopicCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getTopicCount(&call->result->intValue, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallGetTopicCountInt(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getTopicCountInt(&call->result->intValue, call->args[0].intValue, call->args[1].intValue);
}

int Generics::sheepCallHasTopicsLeft(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->hasTopicsLeft(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallIncGameVariableInt(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->incGameVariableInt(call->args[0].stringValue);
}

int Generics::sheepCallIncNounVerbCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->incNounVerbCount(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallIncreaseScore(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->increaseScore(call->args[0].intValue);
}

int Generics::sheepCallIsCurrentLocation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isCurrentLocation(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallIsCurrentTime(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isCurrentTime(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallResetCaseLogic(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->resetCaseLogic();
}

int Generics::sheepCallResetGameData(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->resetGameData();
}

int Generics::sheepCallSetChatCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setChatCount(call->args[0].stringValue, (uint32)call->args[1].intValue);
}

int Generics::sheepCallSetFlag(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setFlag(call->args[0].stringValue);
}

int Generics::sheepCallSetGameTimer(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setGameTimer(call->args[0].stringValue, call->args[1].stringValue, call->args[2].intValue);
}

int Generics::sheepCallSetGameVariableInt(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setGameVariableInt(call->args[0].stringValue, call->args[1].intValue);
}

int Generics::sheepCallSetNounVerbCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setNounVerbCount(call->args[0].stringValue, call->args[1].stringValue, (uint32)call->args[2].intValue);
}

int Generics::sheepCallSetTopicCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setTopicCount(call->args[0].stringValue, call->args[1].stringValue, (uint32)call->args[2].intValue);
}

int Generics::sheepCallIncNounVerbCountBoth(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->incNounVerbCountBoth(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallSetNounVerbCountBoth(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setNounVerbCountBoth(call->args[0].stringValue, call->args[1].stringValue, (uint32)call->args[2].intValue);
}

int Generics::sheepCallTriggerNounVerb(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->triggerNounVerb(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallWasLastLocation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->wasLastLocation(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallWasLastTime(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->wasLastTime(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallDrawFilledRect(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->drawFilledRect(call->args[0].intValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue, (uint8)call->args[4].intValue, (uint8)call->args[5].intValue, (uint8)call->args[6].intValue);
}

int Generics::sheepCallFollowOnDrivingMap(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->followOnDrivingMap(call->args[0].intValue);
}

int Generics::sheepCallGetRandomFloat(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getRandomFloat(&call->result->floatValue, call->args[0].floatValue, call->args[1].floatValue);
}

int Generics::sheepCallGetRandomInt(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getRandomInt(&call->result->intValue, call->args[0].intValue, call->args[1].intValue);
}

int Generics::sheepCallPlayFullScreenMovie(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->playMovie(call->preload, call->wait, call->args[0].stringValue, true, true);
}

int Generics::sheepCallPlayFullScreenMovieX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->playMovie(call->preload, call->wait, call->args[0].stringValue, true, call->args[1].intValue != 0);
}

int Generics::sheepCallPlayMovie(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->playMovie(call->preload, call->wait, call->args[0].stringValue, false, true);
}

int Generics::sheepCallSetVerbModal(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setVerbModal(call->args[0].intValue);
}

int Generics::sheepCallSidneySearchLoadSubject(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->sidneySearchLoadSubject(call->args[0].stringValue);
}

int Generics::sheepCallStartVerbCancel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startVerbCancel();
}

int Generics::sheepCallStopVerbCancel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopVerbCancel();
}

int Generics::sheepCallDumpInsetNames(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpInsetNames();
}

int Generics::sheepCallHideInset(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->hideInset();
}

int Generics::sheepCallHidePlate(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->hidePlate(call->args[0].stringValue);
}

int Generics::sheepCallShowInset(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->showInset(call->args[0].stringValue);
}

int Generics::sheepCallShowPlate(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->showPlate(call->args[0].stringValue);
}

int Generics::sheepCallCombineInvItems(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->combineInvItems(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue);
}

int Generics::sheepCallDoesEgoHaveInvItem(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->doesEgoHaveInvItem(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallDoesGabeHaveInvItem(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->doesGabeHaveInvItem(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallDoesGraceHaveInvItem(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->doesGraceHaveInvItem(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallDumpEgoActiveInvItem(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpEgoActiveInvItem();
}

int Generics::sheepCallEgoTakeInvItem(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->egoTakeInvItem(call->args[0].stringValue);
}

int Generics::sheepCallHideInventory(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->hideInventory();
}

int Generics::sheepCallInventoryInspect(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->inventoryInspect(call->args[0].stringValue);
}

int Generics::sheepCallInventoryUnInspect(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->inventoryUnInspect();
}

int Generics::sheepCallIsActiveInvItem(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isActiveInvItem(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallIsTopLayerInventory(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isTopLayerInventory(&call->result->intValue);
}

int Generics::sheepCallSetEgoActiveInvItem(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setEgoActiveInvItem(call->args[0].stringValue);
}

int Generics::sheepCallSetInvItemStatus(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setInvItemStatus(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallSetPamphletPage(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setPamphletPage(call->args[0].intValue);
}

int Generics::sheepCallTurnLSRPageLeft(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->turnLSRPageLeft();
}

int Generics::sheepCallTurnLSRPageRight(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->turnLSRPageRight();
}

int Generics::sheepCallShowInventory(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->showInventory();
}

int Generics::sheepCallBuildModelLodKeys(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->buildModelLodKeys(call->args[0].stringValue, call->args[1].floatValue, call->args[2].floatValue, call->args[3].intValue);
}

int Generics::sheepCallClearModelShadowTexture(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelShadowTexture(0, call->args[0].stringValue, "");
}

int Generics::sheepCallClearPropGAS(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearPropGAS(call->wait, call->args[0].stringValue);
}

int Generics::sheepCallDisableHitTestModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setHitTestModelEnabled(call->args[0].stringValue, false);
}

int Generics::sheepCallDisableModelShadow(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelShadowEnabled(call->args[0].stringValue, false);
}

int Generics::sheepCallDoesModelExist(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->doesModelExist(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallDoesSceneModelExist(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->doesSceneModelExist(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallDoesActorExist(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->doesActorExist(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallAddModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addModel(call->preload, call->args[0].stringValue);
}

int Generics::sheepCallAddActor(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addActor(call->preload, call->args[0].stringValue);
}

int Generics::sheepCallAddPosition(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addPosition(call->preload, call->args[0].stringValue);
}

int Generics::sheepCallDumpModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpModel(call->args[0].stringValue);
}

int Generics::sheepCallDumpModelNames(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpModelNames();
}

int Generics::sheepCallDumpSceneModelNames(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpSceneModelNames();
}

int Generics::sheepCallEnableHitTestModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setHitTestModelEnabled(call->args[0].stringValue, true);
}

int Generics::sheepCallEnableModelShadow(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelShadowEnabled(call->args[0].stringValue, true);
}

int Generics::sheepCallHideAllModels(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setAllModelsVisible(0);
}

int Generics::sheepCallHideModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelVisible(call->args[0].stringValue, 0);
}

int Generics::sheepCallHideModelGroup(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelGroupVisible(call->args[0].stringValue, 0);
}

int Generics::sheepCallHideSceneModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSceneModelVisible(call->args[0].stringValue, 0);
}

int Generics::sheepCallIsModelVisible(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isModelVisible(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallIsSceneModelVisible(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isSceneModelVisible(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallSetPropGAS(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setPropGAS(call->preload, call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallSetModelAmbientRange(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelAmbientRange(call->args[0].stringValue, call->args[1].floatValue);
}

int Generics::sheepCallSetModelLighting(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelLighting(call->args[0].stringValue, call->args[1].floatValue, call->args[2].intValue, call->args[3].intValue, call->args[4].intValue);
}

int Generics::sheepCallSetModelShadowTexture(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelShadowTexture(call->preload, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallShowAllModels(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setAllModelsVisible(1);
}

int Generics::sheepCallShowModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelVisible(call->args[0].stringValue, 1);
}

int Generics::sheepCallShowModelGroup(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelGroupVisible(call->args[0].stringValue, 1);
}

int Generics::sheepCallShowSceneModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSceneModelVisible(call->args[0].stringValue, 1);
}

int Generics::sheepCallStartPropFidget(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startPropFidget(call->args[0].stringValue);
}

int Generics::sheepCallStopPropFidget(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopPropFidget(call->wait, call->args[0].stringValue);
}

int Generics::sheepCallAddStreamContent(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addStreamContent(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallAddStreamOutput(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addStreamOutput(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallClearStreamContent(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearStreamContent(call->args[0].stringValue);
}

int Generics::sheepCallClearStreamOutput(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearStreamOutput(call->args[0].stringValue);
}

int Generics::sheepCallDisableStream(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->disableStream(call->args[0].stringValue);
}

int Generics::sheepCallEnableStream(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->enableStream(call->args[0].stringValue);
}

int Generics::sheepCallHideReportGraph(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setReportGraphShown(call->args[0].stringValue, 0);
}

int Generics::sheepCallRemoveStreamContent(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->removeStreamContent(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallRemoveStreamOutput(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->removeStreamOutput(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallSetStreamAction(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setStreamAction(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallSetStreamFilename(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setStreamFilename(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallSetStreamFileTruncate(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setStreamFileTruncate(call->args[0].stringValue, call->args[1].intValue);
}

int Generics::sheepCallShowReportGraph(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setReportGraphShown(call->args[0].stringValue, 1);
}

int Generics::sheepCallCallSceneFunction(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->callSceneFunction(call->wait, call->args[0].stringValue);
}

int Generics::sheepCallDumpLocations(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpLocations();
}

int Generics::sheepCallDumpPosition(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpPosition(call->args[0].stringValue);
}

int Generics::sheepCallDumpPositions(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpPositions();
}

int Generics::sheepCallDumpTimes(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpTimes();
}

int Generics::sheepCallReEnter(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->reEnter(call->wait);
}

int Generics::sheepCallSetAspectRatio(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setAspectRatio(call->args[0].floatValue);
}

int Generics::sheepCallSetGlobalLight(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setGlobalLight(call->args[0].floatValue, call->args[1].floatValue, call->args[2].floatValue);
}

int Generics::sheepCallSetLocation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setLocation(call->wait, call->args[0].stringValue);
}

int Generics::sheepCallSetLocationTime(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setLocationTime(call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallSetScene(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setScene(call->preload, call->args[0].stringValue, true);
}

int Generics::sheepCallSetSceneNoPreloadTextures(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setScene(call->preload, call->args[0].stringValue, false);
}

int Generics::sheepCallSetTime(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setTime(call->wait, call->args[0].stringValue);
}

int Generics::sheepCallUploadSceneLightmaps(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->uploadSceneLightmaps(call->preload, call->args[0].stringValue);
}

int Generics::sheepCallWarp(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->warp(call->wait, call->args[0].stringValue, false, 0);
}

int Generics::sheepCallDisableSound(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->enableSound(call->args[0].stringValue, 0);
}

int Generics::sheepCallEnableSound(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->enableSound(call->args[0].stringValue, 1);
}

int Generics::sheepCallGetVolume(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getVolume(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallPlaySound(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->playSound(call->preload, call->wait, call->args[0].stringValue);
}

int Generics::sheepCallPlaySoundTrack(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->playSoundTrack(call->preload, call->args[0].stringValue);
}

int Generics::sheepCallSetVolume(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setVolume(call->args[0].stringValue, call->args[1].intValue);
}

int Generics::sheepCallStopAllSounds(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopAllSounds();
}

int Generics::sheepCallStopAllSoundTracks(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopAllSoundTracks();
}

int Generics::sheepCallStopSound(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopSound(call->args[0].stringValue);
}

int Generics::sheepCallStopSoundTrack(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopSoundTrack(call->wait, call->args[0].stringValue);
}

} // End of namespace Gk3

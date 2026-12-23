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
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/anim/g_anim.h"
#include "gk3/game/verb_table.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/interface/app.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

struct SoundTypeEntry {
	const char *name;
	uint32 mask;
};

static const int32 kSoundTypeCount = 9;

static const SoundTypeEntry kSoundTypes[kSoundTypeCount] = {
	{ "", 0x10 }, { "global", 0x10 }, { "sfx", 1 }, { "ambient", 2 }, { "music", 4 }, { "score", 4 },
	{ "dialogue", 8 }, { "speech", 8 }, { "talk", 8 }
};

static const int kNoSheepHandle = -1;

int Gk3Engine::getFlagByName(const char *name) {
	int flag;

	findFlagByName(name, &flag);
	if (flag == -1 && isDeveloperMode())
		warning("Error: '%s' is not a valid game flag. Call DumpFlags() to see valid flags.", name);

	return flag;
}

int Gk3Engine::getNounByName(const char *name) {
	int noun;

	stringToNoun(name, &noun);
	if (!noun && isDeveloperMode())
		warning("Error: '%s' is not a valid noun name.", name);

	return noun;
}

int Gk3Engine::getVerbByName(const char *name) {
	int verb;

	stringToVerb(name, &verb);
	if (!verb && isDeveloperMode())
		warning("Error: '%s' is not a valid verb name.", name);

	return verb;
}

int Gk3Engine::getCaseByName(const char *name) {
	int caseId;

	parseCaseName(name, &caseId);
	if (!caseId && isDeveloperMode())
		warning("Error: '%s' is not a valid case name.", name);

	return caseId;
}

int Gk3Engine::getTopicVerbByName(const char *name) {
	int verb = getVerbByName(name);
	if (verb && !VerbTable::isTopic(verb)) {
		if (isDeveloperMode())
			warning("Error: '%s' is not a valid topic verb name.", name);

		return 0;
	}

	return verb;
}

int Gk3Engine::getNonTopicVerbByName(const char *name) {
	int verb = getVerbByName(name);
	if (verb && VerbTable::isTopic(verb)) {
		if (isDeveloperMode())
			warning("Error: '%s' is a topic name, not a verb.", name);

		return 0;
	}

	return verb;
}

int Gk3Engine::getCharacterIndexByName(const char *name) {
	int actor;

	findActorByName(name, &actor);
	if (!actor && isDeveloperMode())
		warning("Error: who the hell is '%s'?", name);

	return actor;
}

int Gk3Engine::getCharacterNounByName(const char *name) {
	int noun = 0;
	int actor = getCharacterIndexByName(name);
	if (actor)
		getActorNoun(actor, &noun);

	return noun;
}

int Gk3Engine::getLocationByName(const char *name, bool errorIfMissing) {
	int location;

	parseLocationCode(name, &location);
	if (!location && errorIfMissing && isDeveloperMode())
		warning("Error: '%s' is not a valid location name. Call DumpLocations() to see valid locations.", name);

	return location;
}

int Gk3Engine::getTimeblockByName(const char *name) {
	int timeblock;

	parseTimeblockCode(name, &timeblock);
	if (!timeblock && isDeveloperMode())
		warning("Error: '%s' is not a valid timeblock. Call DumpTimes() to see valid timeblocks.", name);

	return timeblock;
}

char *Gk3Engine::parseLocationPrefix(char *text, int *location) {
	char *scan = text;

	if (!text || !*text) {
		*location = 0;
		return scan;
	}

	while (Common::isSpace(*scan))
		scan++;

	char code[4] = { 0, 0, 0, 0 };

	for (int i = 0; i < 3 && scan[i]; i++)
		code[i] = scan[i];

	parseLocationCode(code, location);
	if (!*location)
		return nullptr;

	scan += strlen(locationToCode(*location));
	return scan;
}

char *Gk3Engine::parseTimeblockPrefix(char *text, int *timeblock) {
	char *scan = text;

	if (!text || !*text) {
		*timeblock = 0;
		return scan;
	}

	while (Common::isSpace(*scan))
		scan++;

	char code[5] = { 0, 0, 0, 0, 0 };

	for (int i = 0; i < 4 && scan[i]; i++)
		code[i] = scan[i];

	parseTimeblockCode(code, timeblock);
	if (!*timeblock)
		return nullptr;

	scan += strlen(timeblockToCode(*timeblock));
	return scan;
}

int Gk3Engine::getInventoryStatusByName(const char *name) {
	int status;

	stringToInventoryStatus(name, &status);
	if (status == -1 && isDeveloperMode())
		warning("Error: '%s' is not a valid inventory status.", name);

	return status;
}

int Gk3Engine::getGameVariableByName(const char *name) {
	int var;

	findIntVarByName(name, &var);
	if (var == -1 && isDeveloperMode())
		warning("Error: '%s' is not a valid integer game variable name.", name);

	return var;
}

int Gk3Engine::getInventoryItemByName(const char *name) {
	int item;

	findInvItemByName(name, &item);
	if (!item && isDeveloperMode())
		warning("Error: '%s' is not a valid inventory item name.", name);

	return item;
}

uint32 Gk3Engine::getSoundTypeByName(const char *name) {
	uint32 mask = 0;

	for (int32 i = 0; i < kSoundTypeCount; i++) {
		if (stringsEqualIgnoreCase(name, kSoundTypes[i].name)) {
			mask = kSoundTypes[i].mask;
			if (mask)
				return mask;

			break;
		}
	}

	if (isDeveloperMode())
		warning("Error: unrecognized game sound type: %s.", name);

	return mask;
}

int Gk3Engine::getAnimationHandleByName(const char *name, int factoryId) {
	int handle = g_engine->loadAnimHandle(name, factoryId, 0);
	if (!handle || stringsEqualIgnoreCase(objectNameOrEmpty(g_engine->getAnim(handle)), "default")) {
		if (isDeveloperMode())
			warning("Error: animation '%s' does not exist.", name);
	}

	return handle;
}

int Gk3Engine::getModelHandleByName(const char *name) {
	int handle = g_engine->findOrCreateModelHandle(name, -1, 0);
	if (!handle || stringsEqualIgnoreCase(objectNameOrEmpty(g_engine->getModel(handle)), "default")) {
		if (isDeveloperMode())
			warning("Error: model '%s' does not exist.", name);
	}

	return handle;
}

int Gk3Engine::getSceneHandleByName(const char *name, int loadNow) {
	int handle = g_engine->loadSceneHandle(name, loadNow);
	if (!handle || stringsEqualIgnoreCase(objectNameOrEmpty(g_engine->getScene(handle)), "default")) {
		if (isDeveloperMode())
			warning("Error: scene '%s' does not exist.", name);
	}

	return handle;
}

int Gk3Engine::getSpriteHandleByName(const char *name) {
	int handle = g_engine->getSprite(name, 0, 0);
	if (!handle || stringsEqualIgnoreCase(objectNameOrEmpty(g_engine->getSpriteObject(handle)), "default")) {
		if (isDeveloperMode())
			warning("Error: sprite '%s' does not exist.", name);
	}

	return handle;
}

int Gk3Engine::getTextureHandleByName(const char *name) {
	int handle = g_engine->loadTexture(name, 0, 1, 2);
	if (!handle || stringsEqualIgnoreCase(objectNameOrEmpty(g_engine->getTexture(handle)), "default")) {
		if (isDeveloperMode())
			warning("Error: texture '%s' does not exist.", name);
	}

	return handle;
}

int Gk3Engine::loadSheepFile(const char *name) {
	bool failedToOpen = false;
	int handle = g_engine->getApp()->getSheepEngine()->loadSheep(name, true, &failedToOpen);
	if (handle == kNoSheepHandle && isDeveloperMode()) {
		if (failedToOpen)
			warning("Error: unable to find sheep file '%s%s'.", name, ".shp");
		else
			warning("Error: unable to load sheep file '%s%s'. There were errors encountered while trying to compile it.", name, ".shp");
	}

	return handle;
}

bool Gk3Engine::hasActionMgr() {
	return hasApp() && g_engine->getApp()->getActionMgr();
}

bool Gk3Engine::hasCamera() {
	return hasApp() && g_engine->getApp()->getCamera();
}

bool Gk3Engine::hasCameraAngleMgr() {
	return hasApp() && g_engine->getApp()->getCameraAngleMgr();
}

bool Gk3Engine::parseVerticalAnchor(const char *text, int *anchor) {
	if (!text || !*text || stringsEqualIgnoreCase(text, "none") || stringsEqualIgnoreCase(text, "center")) {
		*anchor = 0;
		return true;
	}

	if (stringsEqualIgnoreCase(text, "top")) {
		*anchor = 1;
		return true;
	}

	if (stringsEqualIgnoreCase(text, "bottom")) {
		*anchor = 2;
		return true;
	}

	return false;
}

const char *Gk3Engine::boolToTrueFalse(bool value) {
	return value ? "true" : "false";
}

const char *Gk3Engine::boolToYesNo(bool value) {
	return value ? "yes" : "no";
}

bool Gk3Engine::lessStringsNoCase(const Common::String &first, const Common::String &second) {
	return first.compareToIgnoreCase(second) < 0;
}

void Gk3Engine::sortStringsNoCase(Common::Array<Common::String> *names) {
	Common::sort(names->begin(), names->end(), lessStringsNoCase);
}

} // End of namespace Gk3

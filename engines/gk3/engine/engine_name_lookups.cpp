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
#include "gk3/dev/report_mgr.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/animator.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/collision.h"
#include "gk3/game/generics.h"
#include "gk3/game/inset.h"
#include "gk3/game/model_object.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/noun_object.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/verb_table.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/plate.h"
#include "gk3/persist/class_info.h"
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

static const char *const kIndicatorFontNames[3] = {
	"f_indicator0", "f_indicator1", "f_indicator2"
};

static const char *const kReportGraphNames[2] = {
	"FrameDelay", "PageFaultDelta"
};

static const char *const kTimeblockNames[18] = {
	"No_Time", "Day1_10a", "Day1_12p", "Day1_2p", "Day1_4p", "Day1_6p", "Day2_7a", "Day2_10a", "Day2_12p",
	"Day2_2p", "Day2_5p", "Day2_2a", "Day3_7a", "Day3_10a", "Day3_12p", "Day3_3p", "Day3_6p", "Day3_9p"
};

static const char *const kLocationNames[85] = {
	"No_Location", "Abbes_Office", "Balconies", "Buchellis_Bathroom", "Buchelli_Hiding_Place",
	"Buchelli_Hiding_Place_Parking_Lot", "Buchellis_Room", "Buthanes_Bathoom", "Buthanes_Room", "C_Blanch_Bottom",
	"C_De_Blanchfort", "C_De_Serras_Attic", "C_De_Serras_Barn", "C_De_Serras_Basement", "C_De_Serras_Courtyard",
	"C_De_Serras_EXT", "C_De_Serras_Garage", "C_De_Serras_Library", "C_De_Serras_Winepress", "Couiza_EXT",
	"Couiza_INT", "Coume_Sourde", "Coume_Sourde_Parking_Lot", "Dumb_Waiter_1", "Dumb_Waiter_2", "Emilios_Bathroom",
	"Emilios_Room", "Hotel_Dining_Room", "Hotel_Exterior", "Hotel_Gabes_Bathroom", "Hotel_Gabes_Room", "Hotel_Hall",
	"Hotel_Kitchen", "Hotel_Lobby", "Hotel_Phone_Room", "Howards_Bathroom", "Howards_Room", "Larrys_House_EXT",
	"Larrys_Manuscript_Place", "Larrys_Study", "LErmitage", "LErmitage_Parking_Lot", "LFauteuil_Across_Road",
	"LFauteuil_du_Diable", "LFauteuil_Parking", "LHomme_Mort", "LHomme_Mort_Parking_Lot", "Map", "Moped_Courtyard",
	"Moselys_Room", "Mount_Cardou_Site", "Museum_Lower", "Museum_Upper", "NE_Arm_Hexagram",
	"Parking_Lot_Blanch_Cardou", "Poussins_Tomb", "Rennes_le_Bains_Bar", "Rennes_le_Bains_EXT", "RLC_Cemetary",
	"RLC_Church", "RLC_Street_2", "RLC_Street_3", "RLC_Street_4", "Roque_Negre", "Supply_Closet", "SW_Arm_Hexagram",
	"Temple_Circle_Chamber", "Temple_Hexagram", "Temple_Hexagram_Prechamber", "Temple_Holy_of_Holies",
	"Temple_Porch", "Temple_Square", "Temple_Veil_Chamber", "Temporary_Location", "Tour_Magdala_Bottom",
	"Tour_Magdala_EXT", "Tour_Magdala_Stairs", "Tour_Magdala_Top", "Valley_Roads", "Villa_Bethania_INT",
	"Wilkes_Bathroom", "Wilkes_Dead_Place", "Wilkes_Room", "Woods_Site", "Woods_Site_Parking"
};

static const char *const kCreationModeNames[5] = {
	"default", "dynamic", "placement", "core", "ghost"
};

static const int kActorGenderCount = 34;

static const int kActorGenders[kActorGenderCount] = {
	0, 1, 1, 1, 1, 2, 2, 1, 1, 1,
	2, 1, 1, 2, 1, 2, 1, 2, 1, 2,
	1, 1, 2, 1, 1, 1, 1, 2, 1, 2,
	1, 1, 1, 1
};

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

Actor *Gk3Engine::getActorByName(const char *name, bool *isEgo, bool mustBeCharacter) {
	if (isEgo)
		*isEgo = false;

	if (!getCharacterIndexByName(name) && mustBeCharacter) {
		if (isDeveloperMode())
			warning("Error: who the hell is '%s'?", name);

		return nullptr;
	}

	Actor *actor = nullptr;
	int noun = getNounByName(name);
	if (noun && hasAnimator()) {
		actor = g_engine->getApp()->getAnimator()->findActorById(noun);
		if (actor) {
			if (isEgo) {
				Scene *scene = g_engine->getCurrentScene();
				if (!scene)
					warning("Gk3Engine::getActorByName(): there is no current scene");
				else if (actor == scene->getEgo())
					*isEgo = true;
			}
		} else if (mustBeCharacter && isDeveloperMode()) {
			warning("Error: who the hell is '%s'?", name);
		}
	}

	return actor;
}

bool Gk3Engine::hasValidSceneData() {
	Scene *scene = g_engine->getCurrentScene();
	return scene && scene->getSceneData();
}

Collision *Gk3Engine::getSceneCollisionMap() {
	Scene *scene = g_engine->getCurrentScene();
	if (!scene) {
		if (isDeveloperMode())
			warning("Error: no current scene.");

		return nullptr;
	}

	if (scene->hasCollision())
		return scene->getCollision();

	if (isDeveloperMode())
		warning("Error: current scene has no collision map.");

	return nullptr;
}

Actor *Gk3Engine::getEgo() {
	Scene *scene = g_engine->getCurrentScene();
	if (!scene) {
		if (isDeveloperMode())
			warning("Error: no current scene.");

		return nullptr;
	}

	Actor *ego = scene->getEgo();
	if (!ego && isDeveloperMode())
		warning("Error: current scene has no ego.");

	return ego;
}

Actor *Gk3Engine::getEgoQuiet() {
	Scene *scene = g_engine->getCurrentScene();
	if (scene)
		return scene->getEgo();

	return nullptr;
}

ActorFace *Gk3Engine::getActorFaceByName(const char *name) {
	Actor *actor = getActorByName(name, nullptr, true);
	if (actor)
		return getActorFace(actor);

	return nullptr;
}

ActorFace *Gk3Engine::getActorFace(Actor *actor) {
	ActorFace *face = actor->getFace();
	if (!face && isDeveloperMode())
		warning("Warning: '%s' does not have a properly set up face.", actor->getName());

	return face;
}

HeadTurn *Gk3Engine::getActorHeadByName(const char *name) {
	HeadTurn *head = nullptr;
	Actor *actor = getActorByName(name, nullptr, true);
	if (actor) {
		head = actor->getHead();
		if (!head && isDeveloperMode())
			warning("Warning: '%s' does not have a properly set up head.", name);
	}

	return head;
}

AnimGasProp *Gk3Engine::getGasPropByName(const char *name) {
	AnimGasProp *prop = nullptr;
	int noun = getNounByName(name);
	if (noun) {
		SceneData *sceneData = Generics::getCurrentSceneData("Gk3Engine::getGasPropByName");
		if (!sceneData)
			return nullptr;

		prop = sceneData->getAnimGasPropFromNoun(noun);
		if (!prop && isDeveloperMode())
			warning("Error: '%s' is not a valid GAS prop name.", name);
	}

	return prop;
}

ModelObject *Gk3Engine::getModelObjectByNoun(const char *name) {
	ModelObject *object = nullptr;
	int noun = getNounByName(name);
	if (noun) {
		SceneData *sceneData = Generics::getCurrentSceneData("Gk3Engine::getModelObjectByNoun");
		if (!sceneData)
			return nullptr;

		object = sceneData->getModelFromNoun(noun);
		if (!object && isDeveloperMode())
			warning("Error: '%s' is not a valid model name.", name);
	}

	return object;
}

ModelObject *Gk3Engine::getModelObjectByName(const char *name) {
	SceneData *sceneData = Generics::getCurrentSceneData("Gk3Engine::getModelObjectByName");
	if (!sceneData)
		return nullptr;

	ModelObject *object = sceneData->getModelFromName(name);
	if (!object && isDeveloperMode())
		warning("Error: '%s' is not a valid model name.", name);

	return object;
}

CameraAngle *Gk3Engine::getCameraAngleByName(const char *name) {
	if (!hasCameraAngleMgr()) {
		warning("Gk3Engine::getCameraAngleByName(): there is no camera angle manager");
		return nullptr;
	}

	CameraAngle *angle = g_engine->getApp()->getCameraAngleMgr()->getAngle(name);
	if (!angle && isDeveloperMode())
		warning("Error: '%s' is not a valid camera angle (not found in SIF). Call DumpCameraAngles() to see valid camera angles.", name);

	return angle;
}

Position *Gk3Engine::getPositionByName(const char *name) {
	Scene *scene = g_engine->getCurrentScene();
	if (!scene) {
		warning("Gk3Engine::getPositionByName(): there is no current scene");
		return nullptr;
	}

	Position *position = scene->findPosition(name);
	if (!position && isDeveloperMode())
		warning("Error: '%s' is not a valid position. Call DumpPositions() to see valid positions.", name);

	return position;
}

Plate *Gk3Engine::getInsetPlateByName(const char *name) {
	Inset *inset = Inset::getCurrentInset();
	if (!inset) {
		warning("Gk3Engine::getInsetPlateByName(): there is no current inset");
		return nullptr;
	}

	Plate *plate = inset->findPlateByName(name);
	if (!plate && isDeveloperMode())
		warning("Error: '%s' is not a valid inset plate name.", name);

	return plate;
}

CaptionMgr *Gk3Engine::getCaptionMgr() {
	return g_engine->getApp()->getLayerMgr()->getCaptionMgr();
}

int Gk3Engine::getSceneModelHandleByName(const char *name) {
	int handle = 0;
	ModelObject *object = getModelObjectByName(name);
	if (object) {
		handle = object->getHandle();
		if (!handle || stringsEqualIgnoreCase(objectNameOrEmpty(g_engine->getModel(handle)), "default")) {
			if (isDeveloperMode())
				warning("Error: model '%s' does not exist in scene.", name);
		}
	}

	return handle;
}

bool Gk3Engine::nounHasTopicsLeft(int noun) {
	NounList *nounList = g_engine->getApp()->getActionMgr()->getTopNounList();
	NounObject *object = nounList ? nounList->findNounById(noun) : nullptr;
	if (!object) {
		warning("Gk3Engine::nounHasTopicsLeft(): there is no noun object for the noun %d", noun);
		return false;
	}

	return object->hasActiveTopicAction();
}

void Gk3Engine::preloadGenericsFile(const char *name, const char *context) {
	getApp()->getGenerics()->preloadFile(name, context);
}

Font *Gk3Engine::getIndicatorFont(uint32 size) {
	if (size <= 2)
		return g_engine->getFontMgr()->getFont(kIndicatorFontNames[size]);

	if (isDeveloperMode())
		warning("Error: unrecognized font size: %d. Must be between %d and %d.", size, 0, 2);

	return nullptr;
}

bool Gk3Engine::parseReportGraphName(const char *name, int *graph) {
	int index = searchStringTable(kReportGraphNames, 2, name, false);

	*graph = index == -1 ? -1 : index;
	return index != -1;
}

int Gk3Engine::getReportGraphByName(const char *name) {
	int graph;

	parseReportGraphName(name, &graph);
	if (graph == -1 && isDeveloperMode())
		warning("Error: '%s' is not a valid graph type.", name);

	return graph;
}

ClassInfo *Gk3Engine::getClassInfoByName(const char *name) {
	ClassInfo *classInfo = ClassInfo::findByName(name);
	if (!classInfo && isDeveloperMode())
		warning("Error: '%s' is not an RTTI class.", name);

	return classInfo;
}

void *Gk3Engine::getInstanceBySerial(ClassInfo *classInfo, int serial) {
	void *instance = classInfo->findInstanceBySerial(serial);
	if (!instance && isDeveloperMode())
		warning("Error: %d is not a valid instance serial ID for RTTI class '%s'.", serial, classInfo->getName());

	return instance;
}

ReportStream *Gk3Engine::getReportStreamByName(const char *name) {
	if (!hasReportMgr()) {
		warning("Gk3Engine::getReportStreamByName(): there is no report manager");
		return nullptr;
	}

	ReportMgr *reportMgr = g_engine->getApp()->getReportMgr();
	ReportStream *stream = reportMgr->getStream(reportMgr->findOrCreateStream(name));
	if (!stream && isDeveloperMode())
		warning("Error: unable to access stream '%s'.", name);

	return stream;
}

int Gk3Engine::getStreamActionByName(const char *name) {
	int action = -1;
	if (!parseReportAction(name, &action) && isDeveloperMode())
		warning("Error: '%s' is not a valid action type. Call 'HelpCommand(\"SetStreamAction\")' for information on possible action types.", name);

	return action;
}

uint32 Gk3Engine::getStreamContentByName(const char *name) {
	uint32 content = 0;
	if (!parseReportContent(name, &content) && isDeveloperMode())
		warning("Error: '%s' is not a valid content type. Call 'HelpCommand(\"AddStreamContent\")' for information on possible content types.", name);

	return content;
}

uint32 Gk3Engine::getStreamOutputByName(const char *name) {
	uint32 output = 0;
	if (!parseReportOutput(name, &output) && isDeveloperMode())
		warning("Error: '%s' is not a valid output type. Call 'HelpCommand(\"AddStreamOutput\")' for information on possible output types.", name);

	return output;
}

int Gk3Engine::getKeyByName(const char *name) {
	int key = 0;
	signed char first = (signed char)name[0];
	if (first) {
		if (name[1]) {
			key = lookupKeyCode(name);
		} else if (Common::isAlnum(first)) {
			key = first >= 'a' && first <= 'z' ? first - 32 : first;
		} else if (first == ' ') {
			return 32;
		} else {
			switch (first) {
			case ';':
				key = 0xBA;
				break;

			case '=':
				key = 0xBB;
				break;

			case ',':
				key = 0xBC;
				break;

			case '-':
				key = 0xBD;
				break;

			case '.':
				key = 0xBE;
				break;

			case '/':
				key = 0xBF;
				break;

			case '\'':
				key = 0xDE;
				break;

			case '[':
				key = 0xDB;
				break;

			case '\\':
				key = 0xDC;
				break;

			case ']':
				key = 0xDD;
				break;

			default:
				break;
			}
		}
	}

	if (!key && isDeveloperMode())
		warning("Error: '%s' is not a valid key name. Call 'HelpCommand(\"BindDebugKey\")' for information on possible key names.", name);

	return key;
}

const char *Gk3Engine::checkAliasName(const char *name) {
	size_t length = strcspn(name, "\n\t&;(){}");
	if (length && name[length]) {
		if (isDeveloperMode())
			warning("Error: '%s' is not a valid alias name. Alias names cannot be blank and they cannot contain newlines, tabs, '&', ';', '(', ')', '{', or '}'.", name);

		return nullptr;
	}

	return name;
}

const char *Gk3Engine::checkTemplateName(const char *name) {
	if (!*name)
		return name;

	for (const char *scan = name; *scan; scan++) {
		if (!Common::isAlnum((signed char)*scan) && *scan != '_' && *scan != '|') {
			if (isDeveloperMode())
				warning("Error: '%s' is not a valid template name. Template names must be made up of letters, numbers, or the underscore ('_') character.", "(null)");

			return nullptr;
		}
	}

	return name;
}

const char *Gk3Engine::timeblockToName(int timeblock) {
	return lookupName(kTimeblockNames, 18, timeblockToIndex(timeblock), "timeblockToName");
}

const char *Gk3Engine::locationToName(int location) {
	return lookupName(kLocationNames, 85, locationToIndex(location), "locationToName");
}

const char *Gk3Engine::getCreationModeName(int mode) {
	return lookupName(kCreationModeNames, 5, mode, "getCreationModeName");
}

int Gk3Engine::getActorGender(int actor, int *gender) {
	int index = actorToTableIndex(actor);
	if (index < 0 || index >= kActorGenderCount) {
		warning("Gk3Engine::getActorGender(): actor index %d is outside the table", actor);
		*gender = 0;
		return 0;
	}

	*gender = kActorGenders[index];
	return *gender;
}

} // End of namespace Gk3

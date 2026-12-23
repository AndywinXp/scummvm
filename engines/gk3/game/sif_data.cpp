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

#include "common/array.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/game/action_data.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/sif_data.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/g_stream.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

static const float kDefaultFovDegrees = 60.0f;
static const float kDegreesToRadians = 0.017453292f;
static const int32 kLineBufferSize = 600;
static const int kInspectVerb = 108;
static const int kUninspectVerb = 109;
static const int kAllCase = 83;

const SifData::SectionEntry SifData::kSections[16] = {
	{ "GENERAL", &SifData::parseGeneralLine },
	{ "ACTORS", &SifData::parseActorLine },
	{ "MODELS", &SifData::parseModelLine },
	{ "INSPECT_CAMERAS", &SifData::parseInspectCameraLine },
	{ "ROOM_CAMERAS", &SifData::parseRoomCameraLine },
	{ "CINEMATIC_CAMERAS", &SifData::parseCinematicCameraLine },
	{ "DIALOGUE_CAMERAS", &SifData::parseDialogueCameraLine },
	{ "POSITIONS", &SifData::parsePositionLine },
	{ "REGIONS", &SifData::parseRegionLine },
	{ "TRIGGERS", &SifData::parseTriggerLine },
	{ "LISTENERS", &SifData::parseListenerLine },
	{ "AMBIENT", &SifData::parseAmbientLine },
	{ "ACTIONS", &SifData::parseActionFileLine },
	{ "INSETS", &SifData::parseInsetFileLine },
	{ "CAMERA_TRANSITIONS", &SifData::parseTransitionLine },
	{ "GROUPS", &SifData::parseGroupLine }
};

SifData::SifData(int location, int timeblock, NounList *nouns, ActionData *actions) {
	_nouns = nouns;
	_actions = actions;
	_frontClip = 0.0f;
	_backClip = 0.0f;
	_useSkybox = false;
	_sceneType = 0;
	_defaultFov = kDefaultFovDegrees * kDegreesToRadians;
	_globalLight.pos = Vec3::one;

	Common::String locationCode = Gk3Engine::locationToCode(location);

	loadFile((locationCode + ".sif").c_str(), true);
	loadFile((locationCode + Gk3Engine::timeblockToCode(timeblock) + ".sif").c_str(), false);

	_actionFiles.appendReportingDuplicate("glb_all.nvc", false);

	Common::String timeblockFile = Common::String("glb") + Gk3Engine::timeblockToCode(timeblock) + ".nvc";
	char pathBuffer[260];
	if (g_engine->getFileMgr()->findResourcePath(timeblockFile.c_str(), pathBuffer, 260))
		_actionFiles.appendReportingDuplicate(timeblockFile, false);

	if (Gk3Engine::isDay2Timeblock(timeblock) || Gk3Engine::isDay3Timeblock(timeblock))
		_actionFiles.appendReportingDuplicate("glb_23all.nvc", true);

	if (Gk3Engine::isDay3Timeblock(timeblock))
		_actionFiles.appendReportingDuplicate("glb_3all.nvc", true);

	checkPositionCameras();

	_nouns->addNoun(1037, "scn");
	_nouns->addNoun(67, "");
	_nouns->addNoun(61, "");
	_nouns->addNoun(65, "");
	_nouns->addNoun(63, "");

	Common::Array<int> handled;

	for (uint32 i = 0; i < _inspectCams.size(); i++) {
		InspectCamSpec inspect = _inspectCams[i];
		int noun = inspect.noun;
		if (!noun) {
			noun = _nouns->getNounIdByName(inspect.model.c_str());
			if (!noun)
				noun = _nouns->addDynamicNoun(inspect.model.c_str());
		}

		ActionParams params;

		params.isDefault = true;
		params.action = "InspectObject()";
		_actions->addAction(noun, kInspectVerb, kAllCase, &params, 0);
		params.action = "UnInspect()";
		_actions->addAction(noun, kUninspectVerb, kAllCase, &params, 0);
		handled.push_back(noun);
	}

	ActionParams params;

	params.isDefault = true;
	_nouns->resetCursor();

	while (true) {
		int noun = _nouns->getCurrentNounId();
		if (!noun)
			break;

		bool found = false;

		for (uint32 i = 0; i < handled.size(); i++) {
			if (handled[i] == noun) {
				found = true;
				break;
			}
		}

		if (!found) {
			params.isDefault = true;
			params.action = "InspectObject()";
			_actions->addAction(noun, kInspectVerb, kAllCase, &params, 0);
			params.action = "UnInspect()";
			_actions->addAction(noun, kUninspectVerb, kAllCase, &params, 0);
		}

		_nouns->nextNoun();
	}
}

SifData::SifData(bool dynamicCtor) {
	_nouns = nullptr;
	_actions = nullptr;
	_frontClip = 0.0f;
	_backClip = 0.0f;
	_useSkybox = false;
	_defaultFov = 0.0f;
	_sceneType = 0;
	_globalLight.pos = Vec3::one;
}

SifData::~SifData() {
}

SifData *SifData::createInstance() {
	return new SifData(false);
}

void SifData::serializeFieldsCallback(SifData *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SifData::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const float defaultZeroFloat = 0.0f;
	const int defaultSceneType = 0;

	persist->persistInstanceReference("mpNouns", (void **)&_nouns, ClassInfo::findByName("NounList"));
	persist->persistInstanceReference("mpActions", (void **)&_actions, ClassInfo::findByName("ActionData"));
	Persist::persistString(persist, "mNetPath", &_netPath);
	Persist::persistString(persist, "mSceneModel", &_sceneModel);
	Persist::persistValue(persist, "mFrontClip", &_frontClip);
	Persist::persistValue(persist, "mBackClip", &_backClip);
	Persist::persistString(persist, "mFloorName", &_floorName);
	_boundary.persist(persist, "mBoundary");
	_camBounds.persist(persist, "mCamBounds");
	_globalLight.persist(persist, "mGlobalLight");
	persist->persistStringRange("mSkyNames", _skyNames, _skyNames + 6, 1);
	Persist::persistBool(persist, "mUseSkybox", &_useSkybox, &defaultFalse);
	Persist::persistValue(persist, "mDefaultFOV", &_defaultFov, &defaultZeroFloat);
	persist->persistSceneType("mSceneType", &_sceneType, &defaultSceneType);
	persist->persistDeque("mActors", &_actors, 1);
	_ego.persist(persist, "mEgo");
	persist->persistDeque("mModels", &_models, 1);
	persist->persistDeque("mInspectCams", &_inspectCams, 1);
	persist->persistDeque("mRoomCams", &_roomCams, 1);
	Persist::persistString(persist, "mDefaultCam", &_defaultCam);
	persist->persistDeque("mCineCams", &_cineCams, 1);
	persist->persistDeque("mDlgCams", &_dlgCams, 1);
	persist->persistDeque("mPositions", &_positions, 1);
	persist->persistDeque("mRegions", &_regions, 1);
	persist->persistDeque("mTriggers", &_triggers, 1);
	persist->serializeStringVector("mSoundTrks", &_soundTracks, 1);
	persist->serializeStringVector("mActionFiles", &_actionFiles, 1);
	persist->serializeStringVector("mInsetFiles", &_insetFiles, 1);
	persist->persistDeque("mListeners", &_listeners, 1);
	persist->persistDeque("mTransitions", &_transitions, 1);
	persist->persistMapStringModelGroup("mGroups", &_groups, 3);
	persist->serializeStringVector("mCameraLabels", &_cameraLabels, 1);
}

int32 SifData::splitLineTokens(char *line, bool *overflow) {
	int32 count = 0;
	char *token = g_engine->nextCommaToken(line);

	*overflow = false;

	while (token) {
		if (count >= Gk3Engine::kLineTokenCount) {
			*overflow = true;
			warning("SifData::splitLineTokens(): too many tokens in line %d of %s", g_engine->getLineNumber(), g_engine->getLineFileName());
			break;
		}

		Common::strlcpy(g_engine->getLineToken(count), token, Gk3Engine::kLineTokenSize);
		count++;
		token = g_engine->nextCommaToken(nullptr);
	}

	return count;
}

bool SifData::loadFile(const char *fileName, bool reportMissing) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int handleStorage = 0;
	int fileHandle = *fileMgr->open(&handleStorage, fileName, 1);
	if (!fileHandle) {
		if (reportMissing && Gk3Engine::isDeveloperMode())
			warning("SifData::loadFile(): attempted to load an invalid sif file: %s", fileName);

		return false;
	}

	g_engine->setLineSource(fileName, 0);

	Common::Array<Common::Pair<int32, Common::String> > lines;
	GFileStream stream(fileHandle);
	int32 lineNumber = 0;
	char buffer[kLineBufferSize];
	while (Gk3Engine::readConfigLine(&stream, buffer, kLineBufferSize, &lineNumber)) {
		if (!Gk3Engine::isBlankLine(buffer) && !Gk3Engine::isCommentLine(buffer))
			lines.push_back(Common::Pair<int32, Common::String>(lineNumber, Common::String(buffer)));
	}

	fileMgr->close(fileHandle);

	bool failedAny = false;
	bool active = true;
	LineParser parser = nullptr;

	for (uint32 i = 0; i < lines.size(); i++) {
		char line[kLineBufferSize];

		g_engine->setLineNumber(lines[i].first);
		Common::strlcpy(line, lines[i].second.c_str(), kLineBufferSize);

		if (line[0] == '[') {
			char *body = line + 1;
			Common::String key;

			parser = nullptr;

			if (strchr(body, ';')) {
				char *name = g_engine->splitTokens(body, ";");
				char *flags = g_engine->splitTokens(nullptr, "]");

				key = name ? name : "";
				active = evalHeaderFlags(flags ? flags : "");
			} else if (strchr(body, '=')) {
				char *name = g_engine->splitTokens(body, "=");
				char *rest = g_engine->splitTokens(nullptr, "]");
				Common::String code = rest ? rest : "";

				key = name ? name : "";

				if (!code.empty() && code[0] == '{' && code.lastChar() == '}') {
					code.deleteLastChar();
					code.deleteChar(0);
					active = evalHeaderSheep(code.c_str());
				} else if (Gk3Engine::isDeveloperMode()) {
					warning("SifData::loadFile(): invalid format for header. No braces!");
				}
			} else {
				char *name = g_engine->splitTokens(body, "]");

				key = name ? name : "";
				active = true;
			}

			if (active) {
				for (int32 section = 0; section < 16; section++) {
					if (scumm_stricmp(kSections[section].name, key.c_str()) == 0)
						parser = kSections[section].parser;
				}

				if (!parser && Gk3Engine::isDeveloperMode())
					warning("SifData::loadFile(): unknown header '%s', line %d, file %s", key.c_str(), g_engine->getLineNumber(), fileName);
			}
		} else if (parser && active) {
			failedAny = !(this->*parser)(line) || failedAny;
		}
	}

	return !failedAny;
}

bool SifData::evalHeaderFlags(const char *flags) {
	Common::Array<char> text;
	int32 length = (int32)strlen(flags);
	bool result = true;
	bool failed = false;
	int32 count = 0;
	bool overflow = false;

	text.resize(length + 1);
	memcpy(&text[0], flags, length + 1);
	count = splitLineTokens(&text[0], &overflow);
	for (int32 i = 0; i < count && result; i++) {
		char name[Gk3Engine::kLineTokenSize];
		if (g_engine->parseFirstToken(g_engine->getLineToken(i), name)) {
			int flag = -1;

			Gk3Engine::findFlagByName(name, &flag);
			if (flag == -1) {
				failed = true;

				if (Gk3Engine::isDeveloperMode())
					warning("SifData::evalHeaderFlags(): unknown flag: %s", name);
			} else {
				result = g_engine->getApp()->getFlagMgr()->isFlagSet(flag);
			}
		} else {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::evalHeaderFlags(): error reading flags, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
		}
	}

	return result && !failed;
}

bool SifData::evalHeaderSheep(const char *code) {
	int result = 0;
	if (g_engine->getApp()->getSheepEngine()->evalInt(code, &result))
		return result != 0;

	if (Gk3Engine::isDeveloperMode())
		warning("SifData::evalHeaderSheep(): unable to evaluate Sheep code '%s' - there was an error with its syntax", code);

	return false;
}

void SifData::checkPositionCameras() {
	for (uint32 i = 0; i < _positions.size(); i++) {
		if (_positions[i].camera.empty())
			continue;

		bool found = false;

		for (uint32 j = 0; j < _cameraLabels.size(); j++) {
			if (_cameraLabels[j].compareToIgnoreCase(_positions[i].camera) == 0) {
				found = true;
				break;
			}
		}

		if (!found && Gk3Engine::isDeveloperMode())
			warning("SifData::checkPositionCameras(): position '%s' uses undefined camera '%s'", _positions[i].label.c_str(), _positions[i].camera.c_str());
	}
}

} // End of namespace Gk3

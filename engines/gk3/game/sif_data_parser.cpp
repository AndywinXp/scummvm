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
#include "gk3/base/math_types.h"
#include "gk3/game/action_data.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/noun.h"
#include "gk3/game/sif_data.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/resources/file_mgrs.h"
#include "gk3/resources/streams.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

static const float kDefaultFovDegrees = 60.0f;
static const float kDegreesToRadians = 0.017453292f;
static const int32 kLineBufferSize = 600;
static const int kInspectVerb = 108;
static const int kUninspectVerb = 109;
static const int kAllCase = 83;
static const float kFullColorScale = 0.001953125f;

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
	ClassInfo::registerObject("SifData", this);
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
	ClassInfo::registerObject("SifData", this);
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
	ClassInfo::unregisterObject("SifData", this);
}

ClassInfo *SifData::initClassInfo() {
	return new ClassInfo("SifData", 5, 1208, 500, reinterpret_cast<CreateInstanceFunction>(&SifData::createInstance), reinterpret_cast<PersistCallbackFunction>(&SifData::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *SifData::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SifData", kInstanceKindHeap);
}

void SifData::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

		Gk3Engine::copyTokenChecked(g_engine->getLineFileName(), g_engine->getLineNumber(), g_engine->getLineToken(count), token, Gk3Engine::kLineTokenSize, -1);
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
		Gk3Engine::copyTokenChecked(fileName, lines[i].first, line, lines[i].second.c_str(), kLineBufferSize, -1);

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

bool SifData::parseGeneralLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = false;
	char label[Gk3Engine::kLineTokenSize];

	if (overflow)
		return false;

	if (!g_engine->parseFirstToken(g_engine->getLineToken(0), label)) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseGeneralLine(): unable to read label in [GENERAL], line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	if (scumm_strnicmp(label, "netpath", 7) == 0) {
		if (g_engine->parseNextToken(label)) {
			if (!_netPath.empty())
				_netPath += ";";

			_netPath += label;
		} else {
			failed = true;
		}
	} else if (scumm_strnicmp(label, "frontclip", 8) == 0) {
		failed = !g_engine->parseFloat(&_frontClip);
	} else if (scumm_strnicmp(label, "backclip", 8) == 0) {
		failed = !g_engine->parseFloat(&_backClip);
	} else if (scumm_strnicmp(label, "scene", 5) == 0) {
		if (g_engine->parseNextToken(label))
			_sceneModel = label;
		else
			failed = true;
	} else if (scumm_strnicmp(label, "custom", 7) == 0) {
		if (g_engine->parseNextToken(label)) {
			if (scumm_stricmp(label, "CoordinateDevice") == 0) {
				_sceneType = 4;
			} else if (scumm_stricmp(label, "Circle") == 0) {
				_sceneType = 3;
			} else if (scumm_stricmp(label, "Chess") == 0) {
				_sceneType = 2;
			} else if (scumm_stricmp(label, "Laser") == 0) {
				_sceneType = 7;
			} else if (scumm_stricmp(label, "Bridge") == 0) {
				_sceneType = 1;
			} else if (scumm_stricmp(label, "Angels") == 0) {
				_sceneType = 8;
			} else if (scumm_stricmp(label, "Holy") == 0) {
				_sceneType = 9;
			} else if (scumm_stricmp(label, "Langolier") == 0) {
				_sceneType = 10;
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("SifData::parseGeneralLine(): unknown custom scene type: %s", label);

				_sceneType = 0;
				failed = true;
			}
		} else {
			failed = true;
		}
	} else if (scumm_strnicmp(label, "floor", 5) == 0) {
		if (g_engine->parseNextToken(label))
			_floorName = label;
		else
			failed = true;
	} else if (scumm_strnicmp(label, "boundary", 8) == 0) {
		if (g_engine->parseNextToken(label)) {
			_boundary.name = label;

			for (int32 i = 1; i < count; i++) {
				if (!g_engine->parseFirstToken(g_engine->getLineToken(i), label)) {
					failed = true;
					break;
				}

				Vec2 *target = nullptr;

				if (scumm_stricmp(label, "size") == 0)
					target = &_boundary.size;
				else if (scumm_stricmp(label, "offset") == 0)
					target = &_boundary.offset;

				if (target)
					failed = !g_engine->parseVec2(target) || failed;
			}
		} else {
			failed = true;
		}
	} else if (scumm_strnicmp(label, "cameraBounds", 12) == 0) {
		if (g_engine->parseNextToken(label)) {
			_camBounds.names.push_back(label);

			bool isDynamic = false;

			if (count > 1 && g_engine->parseFirstToken(g_engine->getLineToken(1), label))
				isDynamic = scumm_stricmp(label, "dynamic") != 0;

			_camBounds.isDynamics.push_back(isDynamic);
		} else {
			failed = true;
		}
	} else if (scumm_strnicmp(label, "globalLight", 11) == 0) {
		for (int32 i = 1; i < count; i++) {
			if (!g_engine->parseFirstToken(g_engine->getLineToken(i), label))
				break;

			Vec3 ambient;
			Vec3 *target = nullptr;

			if (scumm_stricmp(label, "pos") == 0 || scumm_stricmp(label, "position") == 0)
				target = &_globalLight.pos;
			else if (scumm_stricmp(label, "ambient") == 0)
				target = &ambient;

			if (!target) {
				failed = true;
				continue;
			}

			failed = !g_engine->parseVec3(target) || failed;
		}
	} else if (scumm_strnicmp(label, "camera", 6) == 0) {
		for (int32 i = 1; i < count; i++) {
			if (!g_engine->parseFirstToken(g_engine->getLineToken(i), label))
				break;

			failed = scumm_stricmp(label, "fov") != 0 || !g_engine->parseAngle(&_defaultFov) || failed;
		}
	} else if (scumm_strnicmp(label, "skybox", 6) == 0) {
		for (int32 i = 1; i < count; i++) {
			if (!g_engine->parseFirstToken(g_engine->getLineToken(i), label)) {
				failed = true;
				break;
			}

			int32 face = -1;

			if (scumm_stricmp(label, "left") == 0)
				face = 0;
			else if (scumm_stricmp(label, "right") == 0)
				face = 1;
			else if (scumm_stricmp(label, "front") == 0)
				face = 2;
			else if (scumm_stricmp(label, "back") == 0)
				face = 3;
			else if (scumm_stricmp(label, "up") == 0)
				face = 4;
			else if (scumm_stricmp(label, "down") == 0)
				face = 5;

			if (face < 0 || !g_engine->parseNextToken(label)) {
				failed = true;
				continue;
			}

			_skyNames[face] = label;
			_useSkybox = true;
		}
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("SifData::parseGeneralLine(): error - don't know what '%s' is, line %d, file %s", label, g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (failed && Gk3Engine::isDeveloperMode())
		warning("SifData::parseGeneralLine(): error reading %s, line %d, file %s", label, g_engine->getLineNumber(), g_engine->getLineFileName());

	return !failed;
}

bool SifData::isUnsetPosition(const Vec3 &position) {
	Vector3 vector(position.x, position.y, position.z);
	return vector.approxEquals(&Vec3::huge.x);
}

bool SifData::parseInspectCameraLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	InspectCamSpec spec;
	char text[Gk3Engine::kLineTokenSize];

	for (int32 i = 0; i < count; i++) {
		bool stop = false;

		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseInspectCameraLine(): error reading inspect camera, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "model") == 0) {
			failed = !g_engine->parseNextToken(text);
			if (failed) {
				stop = true;
			} else if (spec.noun) {
				failed = true;
				stop = true;

				if (Gk3Engine::isDeveloperMode())
					warning("SifData::parseInspectCameraLine(): both model and noun specified, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
			} else {
				spec.spec.label = text;
				spec.model = text;
			}
		} else if (scumm_stricmp(text, "noun") == 0) {
			failed = !g_engine->parseNextToken(text);
			if (failed) {
				stop = true;
			} else if (!spec.model.empty()) {
				failed = true;
				stop = true;

				if (Gk3Engine::isDeveloperMode())
					warning("SifData::parseInspectCameraLine(): both model and noun specified, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
			} else {
				int noun = Gk3Engine::parseNoun(text);
				if (noun) {
					spec.noun = noun;
					spec.spec.label = text;
				} else {
					failed = true;
					stop = true;

					if (Gk3Engine::isDeveloperMode())
						warning("SifData::parseInspectCameraLine(): unknown noun %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());
				}
			}
		} else if (scumm_stricmp(text, "angle") == 0) {
			failed = !g_engine->parseAngle2(&spec.spec.angle);
			stop = failed;
		} else if (scumm_stricmp(text, "pos") == 0) {
			failed = !g_engine->parseVec3(&spec.spec.position);
			stop = failed;
		} else {
			if (scumm_stricmp(text, "FOV") == 0 && Gk3Engine::isDeveloperMode())
				warning("SifData::parseInspectCameraLine(): cannot set FOV for inspect cameras, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			stop = failed;
		}

		if (stop) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseInspectCameraLine(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (spec.spec.angle.isApproxEqual(&Vec2::invalid)) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseInspectCameraLine(): missing/invalid angle, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (isUnsetPosition(spec.spec.position)) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseInspectCameraLine(): missing/invalid pos, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (!failed) {
		if (!_inspectCams.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseInspectCameraLine(): duplicate inspect camera %s (model %s) found, line %d, file %s", spec.spec.label.c_str(), spec.model.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

		if (!_cameraLabels.appendReportingDuplicate(spec.spec.label, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseInspectCameraLine(): duplicate camera %s found, line %d, file %s", spec.spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	return !failed;
}

bool SifData::parseRoomCameraLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	char text[Gk3Engine::kLineTokenSize];
	if (!g_engine->parseFirstToken(g_engine->getLineToken(0), text)) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseRoomCameraLine(): error reading camera, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	CameraSpec spec;
	bool isDefault = false;

	spec.label = text;

	for (int32 i = 1; i < count; i++) {
		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseRoomCameraLine(): error reading room camera, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "angle") == 0) {
			failed = !g_engine->parseAngle2(&spec.angle);
		} else if (scumm_stricmp(text, "pos") == 0) {
			failed = !g_engine->parseVec3(&spec.position);
		} else if (scumm_stricmp(text, "FOV") == 0) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseRoomCameraLine(): cannot set FOV for room cameras, camera %s", spec.label.c_str());
		} else if (scumm_stricmp(text, "default") == 0) {
			isDefault = true;
		}

		if (failed) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseRoomCameraLine(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (spec.angle.isApproxEqual(&Vec2::invalid)) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseRoomCameraLine(): missing/invalid angle, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (isUnsetPosition(spec.position)) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseRoomCameraLine(): missing/invalid pos, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (!failed) {
		if (_roomCams.size() >= 6) {
			if (!_cineCams.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
				warning("SifData::parseRoomCameraLine(): duplicate cinematic camera %s found, line %d, file %s", spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());
		} else {
			if (!_roomCams.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
				warning("SifData::parseRoomCameraLine(): duplicate room camera %s found, line %d, file %s", spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

			if (isDefault || _roomCams.size() == 1)
				_defaultCam = spec.label;
		}

		if (!_cameraLabels.appendReportingDuplicate(spec.label, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseRoomCameraLine(): duplicate camera %s found, line %d, file %s", spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	return !failed;
}

bool SifData::parseCinematicCameraLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	char text[Gk3Engine::kLineTokenSize];
	if (!g_engine->parseFirstToken(g_engine->getLineToken(0), text)) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseCinematicCameraLine(): error reading camera, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	CameraSpec spec;

	spec.label = text;

	for (int32 i = 1; i < count; i++) {
		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseCinematicCameraLine(): error reading camera, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "angle") == 0)
			failed = !g_engine->parseAngle2(&spec.angle);
		else if (scumm_stricmp(text, "pos") == 0)
			failed = !g_engine->parseVec3(&spec.position);
		else if (scumm_stricmp(text, "FOV") == 0)
			failed = !g_engine->parseAngle(&spec.fov);

		if (failed) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseCinematicCameraLine(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (spec.angle.isApproxEqual(&Vec2::invalid)) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseCinematicCameraLine(): missing/invalid angle, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (isUnsetPosition(spec.position)) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseCinematicCameraLine(): missing/invalid pos, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (!failed) {
		if (!_cineCams.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseCinematicCameraLine(): duplicate cinematic camera %s found, line %d, file %s", spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

		if (!_cameraLabels.appendReportingDuplicate(spec.label, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseCinematicCameraLine(): duplicate camera %s found, line %d, file %s", spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	return !failed;
}

bool SifData::parseDialogueCameraLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	char text[Gk3Engine::kLineTokenSize];
	if (!g_engine->parseFirstToken(g_engine->getLineToken(0), text)) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseDialogueCameraLine(): error reading camera, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	DialogueCamSpec spec;

	spec.spec.label = text;

	for (int32 i = 1; i < count; i++) {
		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseDialogueCameraLine(): error reading camera, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "angle") == 0) {
			failed = !g_engine->parseAngle2(&spec.spec.angle);
		} else if (scumm_stricmp(text, "pos") == 0) {
			failed = !g_engine->parseVec3(&spec.spec.position);
		} else if (scumm_stricmp(text, "FOV") == 0) {
			failed = !g_engine->parseAngle(&spec.spec.fov);
		} else if (scumm_stricmp(text, "show") == 0) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseDialogueCameraLine(): 'show' is no longer supported as parameter of dialogue cameras, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
		} else if (scumm_stricmp(text, "final") == 0) {
			spec.isFinal = true;
		} else if (scumm_stricmp(text, "initial") == 0) {
			spec.isInitial = true;
		} else if (scumm_stricmp(text, "dialogue") == 0) {
			failed = !g_engine->parseNextToken(text);
			if (!failed)
				spec.dialogue = text;
		} else if (scumm_stricmp(text, "set") == 0) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseDialogueCameraLine(): 'set' is no longer supported as parameter of dialogue cameras, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
		}

		if (failed) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseDialogueCameraLine(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (spec.spec.angle.isApproxEqual(&Vec2::invalid)) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseDialogueCameraLine(): missing/invalid angle, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (isUnsetPosition(spec.spec.position)) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseDialogueCameraLine(): missing/invalid pos, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (spec.dialogue.empty()) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseDialogueCameraLine(): dialogue not specified, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		failed = true;
	}

	if (!failed) {
		if (!_dlgCams.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseDialogueCameraLine(): duplicate dialogue camera %s found, line %d, file %s", spec.spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

		if (!_cameraLabels.appendReportingDuplicate(spec.spec.label, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseDialogueCameraLine(): duplicate cinematic camera %s found, line %d, file %s", spec.spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	return !failed;
}

bool SifData::parsePositionLine(char *line) {
	PositionSpec spec;
	bool result = parsePositionSpec(line, &spec);
	if (result && !_positions.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
		warning("SifData::parsePositionLine(): duplicate position %s found, line %d, file %s", spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

	return result;
}

bool SifData::parsePositionSpec(char *line, PositionSpec *spec) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	char text[Gk3Engine::kLineTokenSize];
	if (!g_engine->parseFirstToken(g_engine->getLineToken(0), text)) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parsePositionSpec(): error reading position, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	spec->label = text;
	spec->position.x = Vec3::huge.x;
	spec->heading = Vec3::huge.x;

	if (count <= 1)
		return !failed;

	for (int32 i = 1; i < count; i++) {
		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parsePositionSpec(): error reading position, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "pos") == 0) {
			failed = !g_engine->parseVec3(&spec->position);
		} else if (scumm_stricmp(text, "heading") == 0) {
			failed = !g_engine->parseAngle(&spec->heading);
		} else if (scumm_stricmp(text, "camera") == 0) {
			failed = !g_engine->parseNextToken(text);
			if (!failed)
				spec->camera = text;
		}

		if (failed) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parsePositionSpec(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (!failed) {
		if (spec->position.x == Vec3::huge.x) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parsePositionSpec(): position %s positionSpec has not been set, line %d, file %s", spec->label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

			spec->position = Vec3::zero;
		}

		if (spec->heading == Vec3::huge.x) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parsePositionSpec(): position %s heading has not been set, line %d, file %s", spec->label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

			spec->heading = 0.0f;
		}
	}

	return !failed;
}

bool SifData::parseRegionLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	char text[Gk3Engine::kLineTokenSize];
	if (!g_engine->parseFirstToken(g_engine->getLineToken(0), text)) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseRegionLine(): error reading region, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	RegionSpec spec;

	spec.label = text;

	for (int32 i = 1; i < count; i++) {
		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseRegionLine(): error reading region, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "rect") == 0)
			failed = !g_engine->parseRect4(&spec.rect);

		if (failed) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseRegionLine(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (!failed && !_regions.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
		warning("SifData::parseRegionLine(): duplicate region %s found, line %d, file %s", spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

	return !failed;
}

bool SifData::parseTriggerLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	TriggerSpec spec;
	char text[Gk3Engine::kLineTokenSize];

	for (int32 i = 0; i < count; i++) {
		bool stop = false;

		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseTriggerLine(): error reading trigger, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "rect") == 0) {
			failed = !g_engine->parseRect4(&spec.rect);
			stop = failed;
		} else if (scumm_stricmp(text, "noun") == 0) {
			failed = !g_engine->parseNextToken(text);
			if (failed) {
				stop = true;
			} else {
				int noun = Gk3Engine::parseNoun(text);
				if (noun) {
					spec.noun = noun;
				} else {
					failed = true;
					stop = true;

					if (Gk3Engine::isDeveloperMode())
						warning("SifData::parseTriggerLine(): unknown noun %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());
				}
			}
		} else {
			stop = failed;
		}

		if (stop) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseTriggerLine(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (!spec.noun) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseTriggerLine(): no noun specified, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		failed = true;
	}

	if (!failed) {
		if (!_triggers.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseTriggerLine(): duplicate trigger %s found, line %d, file %s", Gk3Engine::nounToString(spec.noun).c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

		_nouns->addNoun(spec.noun, "");
	}

	return !failed;
}

bool SifData::parseListenerLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	ListenerSpec spec;
	char text[Gk3Engine::kLineTokenSize];

	for (int32 i = 0; i < count; i++) {
		bool stop = false;

		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseListenerLine(): error reading Listener, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "dialogue") == 0) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				spec.dialogue = text;
		} else if (scumm_stricmp(text, "talk") == 0) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				spec.talk = text;
		} else if (scumm_stricmp(text, "listen") == 0) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				spec.listen = text;
		} else if (scumm_stricmp(text, "enter") == 0) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				spec.enter = text;
		} else if (scumm_stricmp(text, "exit") == 0) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				spec.exitAnim = text;
		} else if (scumm_stricmp(text, "actor") == 0) {
			failed = !g_engine->parseNextToken(text);
			if (failed) {
				stop = true;
			} else {
				int noun = Gk3Engine::parseNoun(text);
				if (noun) {
					spec.actor = noun;
				} else {
					failed = true;
					stop = true;

					if (Gk3Engine::isDeveloperMode())
						warning("SifData::parseListenerLine(): unknown actor %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());
				}
			}
		} else {
			stop = failed;
		}

		if (stop) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseListenerLine(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (spec.dialogue.empty()) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseListenerLine(): no dialogue specified, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		failed = true;
	}

	if (!spec.actor) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseListenerLine(): no listener specified, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		failed = true;
	}

	if (!failed && !_listeners.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
		warning("SifData::parseListenerLine(): duplicate listener %s for dialogue %s found, line %d, file %s", Gk3Engine::nounToString(spec.actor).c_str(), spec.dialogue.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

	return !failed;
}

bool SifData::parseAmbientLine(char *line) {
	if (!_soundTracks.appendReportingDuplicate(Common::String(line), false) && Gk3Engine::isDeveloperMode())
		warning("SifData::parseAmbientLine(): duplicate ambient soundtrack %s found", line);

	return true;
}

bool SifData::parseActionFileLine(char *line) {
	if (!_actionFiles.insertUnique(Common::String(line)) && Gk3Engine::isDeveloperMode())
		warning("SifData::parseActionFileLine(): duplicate action file %s found", line);

	return true;
}

bool SifData::parseInsetFileLine(char *line) {
	if (!_insetFiles.insertUnique(Common::String(line)) && Gk3Engine::isDeveloperMode())
		warning("SifData::parseInsetFileLine(): duplicate inset file %s found", line);

	return true;
}

bool SifData::parseTransitionLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	char text[Gk3Engine::kLineTokenSize];
	if (!g_engine->parseFirstToken(g_engine->getLineToken(0), text)) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseTransitionLine(): error reading transition, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	TransitionSpec spec;

	spec.label = text;

	for (int32 i = 1; i < count; i++) {
		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseTransitionLine(): error reading transition, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "type") == 0) {
			failed = !g_engine->parseNextToken(text);
			if (!failed)
				spec.type = text;
		} else if (scumm_stricmp(text, "target") == 0) {
			failed = !g_engine->parseNextToken(text);
			if (!failed)
				spec.target = text;
		}

		if (failed) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseTransitionLine(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (!failed && !_transitions.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
		warning("SifData::parseTransitionLine(): duplicate transition %s found, line %d, file %s", spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

	return !failed;
}

bool SifData::parseActorLine(char *line) {
	ActorSpec spec;
	bool result = parseActorSpec(line, &spec);
	if (result) {
		if (spec.ego) {
			_ego = spec;
		} else if (!_actors.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode()) {
			warning("SifData::parseActorLine(): duplicate actor %s found, line %d, file %s", spec.model.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());
		}

		_nouns->addNoun(spec.noun, spec.model.c_str());
	}

	return result;
}

bool SifData::parseActorSpec(char *line, ActorSpec *spec) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = false;
	char key[Gk3Engine::kLineTokenSize];
	char value[Gk3Engine::kLineTokenSize];

	for (int32 i = 0; i < count; i++) {
		bool ok = true;

		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), key)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseActorSpec(): error reading actor, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(key, "model") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->model = value;
		} else if (scumm_stricmp(key, "noun") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok) {
				int noun = Gk3Engine::parseNoun(value);
				if (noun) {
					spec->noun = noun;
				} else {
					if (Gk3Engine::isDeveloperMode())
						warning("SifData::parseActorSpec(): unknown noun %s, line %d, file %s", value, g_engine->getLineNumber(), g_engine->getLineFileName());

					ok = false;
				}
			}
		} else if (scumm_stricmp(key, "pos") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->posLabel = value;
		} else if (scumm_stricmp(key, "idle") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->idleAnim = value;
		} else if (scumm_stricmp(key, "talk") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->talkAnim = value;
		} else if (scumm_stricmp(key, "listen") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->listenAnim = value;
		} else if (scumm_stricmp(key, "ego") == 0) {
			spec->ego = true;
		} else if (scumm_stricmp(key, "initAnim") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->initAnim = value;
		} else if (scumm_stricmp(key, "hidden") == 0) {
			spec->hidden = true;
		} else if (scumm_stricmp(key, "fullLighting") == 0) {
			spec->fixedLight = true;
			spec->fullLight.x = Vec3::one.x * 0.5f;
			spec->fullLight.y = Vec3::one.y * 0.5f;
			spec->fullLight.z = Vec3::one.z * 0.5f;
			spec->ambientRange = 0.0f;
			spec->swAmbientRange = 0.0f;
		} else if (scumm_stricmp(key, "fullColor") == 0) {
			ok = g_engine->parseVec3(&spec->fullLight);
			if (ok) {
				spec->fixedLight = true;
				spec->fullLight.x = spec->fullLight.x * kFullColorScale;
				spec->fullLight.y = spec->fullLight.y * kFullColorScale;
				spec->fullLight.z = spec->fullLight.z * kFullColorScale;
			}
		} else if (scumm_stricmp(key, "shadow") == 0) {
			spec->shadow = true;
		} else if (scumm_stricmp(key, "shadowtex") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok) {
				spec->shadow = true;
				spec->shadowTexture = value;
			}
		} else if (scumm_stricmp(key, "noShadow") == 0) {
			spec->shadow = false;
		} else if (scumm_stricmp(key, "ambientRange") == 0) {
			float range = 0.0f;

			ok = g_engine->parseFloat(&range);
			if (ok) {
				spec->ambientRange = range;
				spec->swAmbientRange = range;
			}
		} else if (scumm_stricmp(key, "hwAmbientRange") == 0) {
			ok = g_engine->parseFloat(&spec->ambientRange);
		} else if (scumm_stricmp(key, "swAmbientRange") == 0) {
			ok = g_engine->parseFloat(&spec->swAmbientRange);
		} else {
			ok = false;
		}

		if (!ok) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseActorSpec(): error reading %s, line %d, file %s", key, g_engine->getLineNumber(), g_engine->getLineFileName());
		}
	}

	if (spec->model.empty()) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseActorSpec(): no model specified, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (!spec->noun) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseActorSpec(): no noun specified, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	return !failed;
}

bool SifData::parseModelLine(char *line) {
	ModelSpec spec;
	bool result = parseModelSpec(line, &spec);
	if (result) {
		if (!_models.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseModelLine(): duplicate model %s found, line %d, file %s", spec.model.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

		if (spec.noun)
			_nouns->addNoun(spec.noun, spec.model.c_str(), spec.verb);
	}

	return result;
}

bool SifData::parseModelSpec(char *line, ModelSpec *spec) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = false;
	char key[Gk3Engine::kLineTokenSize];
	char value[Gk3Engine::kLineTokenSize];

	for (int32 i = 0; i < count; i++) {
		bool ok = true;

		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), key)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseModelSpec(): error reading model, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(key, "model") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->model = value;
		} else if (scumm_stricmp(key, "noun") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok) {
				int noun = Gk3Engine::parseNoun(value);
				if (noun) {
					spec->noun = noun;
				} else {
					if (Gk3Engine::isDeveloperMode())
						warning("SifData::parseModelSpec(): unknown noun %s, line %d, file %s", value, g_engine->getLineNumber(), g_engine->getLineFileName());

					ok = false;
				}
			}
		} else if (scumm_stricmp(key, "verb") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok) {
				int verb = 0;

				Gk3Engine::stringToVerb(value, &verb);
				if (verb) {
					spec->verb = verb;
				} else {
					if (Gk3Engine::isDeveloperMode())
						warning("SifData::parseModelSpec(): unknown verb %s, line %d, file %s", value, g_engine->getLineNumber(), g_engine->getLineFileName());

					ok = false;
				}
			}
		} else if (scumm_stricmp(key, "type") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok) {
				if (scumm_stricmp(value, "scene") == 0) {
					spec->type = 4;
				} else if (scumm_stricmp(value, "prop") == 0) {
					spec->type = 2;
				} else if (scumm_stricmp(value, "gasprop") == 0) {
					spec->type = 3;
				} else if (scumm_stricmp(value, "hittest") == 0) {
					spec->type = 5;
				} else if (scumm_stricmp(value, "noclick") == 0) {
					spec->type = 6;
				} else {
					if (Gk3Engine::isDeveloperMode())
						warning("SifData::parseModelSpec(): unknown type %s, line %d, file %s", value, g_engine->getLineNumber(), g_engine->getLineFileName());

					ok = false;
				}
			}
		} else if (scumm_stricmp(key, "initAnim") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->initAnim = value;
		} else if (scumm_stricmp(key, "hidden") == 0) {
			spec->hidden = true;
		} else if (scumm_stricmp(key, "fullLighting") == 0) {
			spec->fixedLight = true;
			spec->fullLight.x = Vec3::one.x * 0.5f;
			spec->fullLight.y = Vec3::one.y * 0.5f;
			spec->fullLight.z = Vec3::one.z * 0.5f;
			spec->ambientRange = 0.0f;
			spec->swAmbientRange = 0.0f;
		} else if (scumm_stricmp(key, "fullColor") == 0) {
			ok = g_engine->parseVec3(&spec->fullLight);
			if (ok) {
				spec->fixedLight = true;
				spec->fullLight.x = spec->fullLight.x * kFullColorScale;
				spec->fullLight.y = spec->fullLight.y * kFullColorScale;
				spec->fullLight.z = spec->fullLight.z * kFullColorScale;
			}
		} else if (scumm_stricmp(key, "shadow") == 0) {
			spec->shadow = true;
		} else if (scumm_stricmp(key, "noShadow") == 0) {
			spec->shadow = false;
		} else if (scumm_stricmp(key, "shadowtex") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok) {
				spec->shadow = true;
				spec->shadowTexture = value;
			}
		} else if (scumm_stricmp(key, "gas") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->gasFile = value;
		} else if (scumm_stricmp(key, "ambientRange") == 0) {
			float range = 0.0f;

			ok = g_engine->parseFloat(&range);
			if (ok) {
				spec->ambientRange = range;
				spec->swAmbientRange = range;
			}
		} else if (scumm_stricmp(key, "hwAmbientRange") == 0) {
			ok = g_engine->parseFloat(&spec->ambientRange);
		} else if (scumm_stricmp(key, "swAmbientRange") == 0) {
			ok = g_engine->parseFloat(&spec->swAmbientRange);
		} else {
			ok = false;
		}

		if (!ok) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseModelSpec(): error reading %s, line %d, file %s", key, g_engine->getLineNumber(), g_engine->getLineFileName());
		}
	}

	if (spec->fixedLight && (spec->type == 4 || spec->type == 5 || spec->type == 6)) {
		spec->fixedLight = false;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseModelSpec(): scene model %s cannot use fixed lighting, line %d, file %s", spec->model.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	return !failed;
}

bool SifData::parseGroupLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	ModelGroup group;
	char key[Gk3Engine::kLineTokenSize];

	for (int32 i = 0; i < count; i++) {
		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), key)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseGroupLine(): error reading group, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(key, "label") != 0) {
			bool duplicate = false;

			for (uint32 j = 0; j < group.modelNames.size(); j++) {
				if (group.modelNames[j].compareToIgnoreCase(key) == 0) {
					duplicate = true;
					break;
				}
			}

			group.modelNames.push_back(key);

			if (duplicate && Gk3Engine::isDeveloperMode())
				warning("SifData::parseGroupLine(): duplicate model '%s' found in group '%s', line %d, file %s", key, group.name.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		failed = !g_engine->parseNextToken(key);
		if (failed) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseGroupLine(): error reading '%s', line %d, file %s", key, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}

		group.name = key;
	}

	if (!failed) {
		Common::Pair<Common::String, ModelGroup> entry(group.name, group);
		if (!_groups.insert(entry).second && Gk3Engine::isDeveloperMode())
			warning("SifData::parseGroupLine(): duplicate model group '%s' found, line %d, file %s", group.name.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	return failed;
}

} // End of namespace Gk3

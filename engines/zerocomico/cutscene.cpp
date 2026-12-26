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

#include "common/scummsys.h"
#include "common/str.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "zerocomico/anim_set.h"
#include "zerocomico/audio_film.h"
#include "zerocomico/character.h"
#include "zerocomico/cutscene.h"
#include "zerocomico/e3d/body.h"
#include "zerocomico/engine_state.h"
#include "zerocomico/interface.h"
#include "zerocomico/savegame.h"
#include "zerocomico/text_stream.h"
#include "zerocomico/world.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

const int kKeyActionCount = 41;
const int kKeyActionInterface = 34;
const int kKeyActionSkip = 36;
const int kKeyPause = 25;
const int kKeyInfo = 59;
const int kKeySnapshot = 68;
const int kStateOperating = 29;
const int kCameraModeScripted = 3;
const int kEntityKindCamera = 1;
const int kEntityKindLight = 2;
const uint32 kEntityCutBody = 1;
const uint32 kEntityHiddenByCut = 2;
const int kEntityFlagReplaceable = 32;
const int kEntityFlagLinked = 64;
const int kAnimStatusPlaying = 2;
const int kAnimStatusLooping = 4;
const int kCharacterAliveFlag = 4;
const int kSoundClassCutScene = 4;
const int kSoundClassSpeech = 2;
const int kSoundPlayClass = 3;

enum CutEventType {
	kEventCamera = 1,
	kEventPlaySample = 2,
	kEventLoopSample = 3,
	kEventStopSample = 4,
	kEventPlayText = 5,
	kEventStopText = 6,
	kEventFadeIn = 7,
	kEventFadeOut = 8,
	kEventCode = 9,
	kEventRenderCode = 10,
	kEventPlayMusic = 11,
	kEventMusicVolume = 12,
	kEventEnvSound = 13
};

static bool hasEventSlot(Cut *cut) {
	if (cut->_eventCount >= Cut::kMaxEvents) {
		warning("Cut::parseEvents(): cut %s has more than %d events", cut->_name, (int)Cut::kMaxEvents);

		return false;
	}

	return true;
}

static void copyEventText(char *destination, uint32 size, const char *source) {
	if (strlen(source) >= size) {
		warning("Cut::parseEvents(): text '%s' does not fit in %u bytes", source, size);
	}

	Common::strlcpy(destination, source, size);
}

static int defaultMusicVolume(ZeroComicoEngine *engine) {
	return (int)(int64)engine->_audioManager->_classVolumeDefault[0];
}

static bool readEventToken(ZeroComicoEngine *engine, TextStream *stream, char *buffer) {
	int32 result = stream->getToken(buffer);

	if (result < 0) {
		engine->_debugLog->logError("Errore nel parsing %d", result);

		return false;
	}

	return true;
}

CameraSystem::CameraSystem(ZeroComicoEngine *owner) : _engine(owner), _spotCameraPreviousValid(false), _orbitCameraAngle(0.0f) {
}

int CameraSystem::updateVisibleZones() {
	World *world = &_engine->_world;
	Scene *scene = world->_scene;
	Vec3 cameraPosition;
	Vec3 eye;
	Vec3 target;
	Vec3 fieldOfView;
	bool changed = false;

	if (!world->_currentCameraEntity) {
		return 1;
	}

	world->_currentCameraEntity->getVector(&cameraPosition, 0);

	for (NamedNode *node = world->_currentRoom->_portals._first; node; node = node->_next) {
		Portal *portal = static_cast<Portal *>(node);

		world->_currentCameraEntity->getVector(&eye, 0);
		world->_currentCameraEntity->getVector(&target, 1);
		world->_currentCameraEntity->getVector(&fieldOfView, 7);
		portal->_visible = portal->isVisibleFrom(eye._x, eye._y, eye._z, target._x, target._y, target._z, fieldOfView._x);

		if (portal->_visible) {
			if (!portal->_crossed) {
				changed = true;
				portal->_crossed = 1;
			}
		} else if (portal->_crossed) {
			changed = true;
			portal->_crossed = 0;
		}
	}

	if (changed) {
		scene->resetTransient();
		world->enterRoom(world->_currentRoom, 1);

		for (NamedNode *node = world->_currentRoom->_portals._first; node; node = node->_next) {
			Portal *portal = static_cast<Portal *>(node);

			if (portal->_crossed) {
				scene->showSet(portal->_set);

				for (NamedNode *other = world->_characters._first; other; other = other->_next) {
					Character *character = static_cast<Character *>(other);

					if (character->_room && scumm_stricmp(character->_room->_name, portal->_targetRoomName) == 0 && (character->_flags & kCharacterAliveFlag) != 0) {
						scene->show(character->_entity, 1);
					}
				}
			}
		}
	}

	return 1;
}

void CameraSystem::spotCameraStep(void *userData, float *parentMatrix, float *parentPosition, float *matrix, float *position, int time, int frames) {
	Interface *inventoryInterface = static_cast<Interface *>(userData);
	Matrix3 rotation;

	rotation.fromEuler(0.0f, inventoryInterface->_startAngle, 0.0f);
	reinterpret_cast<Matrix3 *>(matrix)->multiply(reinterpret_cast<Matrix3 *>(matrix), &rotation);
}

void CameraSystem::orbitCameraStep(void *userData, float *parentMatrix, float *parentPosition, float *matrix, float *position, int time, int frames) {
	CameraSystem *cameraSystem = g_engine->_cameraSystem;
	GameObject *object = static_cast<GameObject *>(userData);
	Vec3 scaled;
	Matrix3 scaling;
	Matrix3 rotation;

	if (parentPosition) {
		position[0] = parentPosition[0];
		position[1] = parentPosition[1];
		position[2] = parentPosition[2];
	}

	Vec3::scale(&scaled, &object->_size, 1000.0f);
	scaling.setDiagonal(scaled._x, scaled._y, scaled._z);
	rotation.fromEuler(-cameraSystem->_orbitCameraAngle, cameraSystem->_orbitCameraAngle, -cameraSystem->_orbitCameraAngle);
	scaling.multiply(&scaling, &rotation);
	reinterpret_cast<Matrix3 *>(matrix)->multiply(reinterpret_cast<Matrix3 *>(matrix), &scaling);
	cameraSystem->_orbitCameraAngle = (float)((double)cameraSystem->_orbitCameraAngle + 0.005235987755982988);
}

CutEvent::CutEvent() : _type(0), _param(0), _speechEntries(nullptr), _sample(nullptr), _frame(0), _buffer(nullptr) {
	_text[0] = 0;
}

CutEvent::~CutEvent() {
	if (_buffer) {
		delete[] static_cast<char *>(_buffer);
		_buffer = nullptr;
	}
}

Cut::Cut(ZeroComicoEngine *engine) : _engine(engine), _mode(kModeNormal), _flags(0), _currentEvent(0), _eventCount(0), _tick(0), _cameraEventCount(0), _paused(0), _bodySet(nullptr), _mainBody(nullptr), _hiddenEntity(nullptr), _replacementEntity(nullptr) {
	_pathName[0] = 0;

	for (int i = 0; i < kMaxEvents; ++i) {
		_events[i]._type = 0;
		memset(_events[i]._text, 0, sizeof(_events[i]._text));
		_events[i]._param = 0;
		_events[i]._speechEntries = nullptr;
		_events[i]._sample = nullptr;
		_events[i]._frame = 0;
		_events[i]._buffer = nullptr;
		_events[i]._code._waitCounter = 0;
		_events[i]._code._compileId = 0;
		_events[i]._code._type = 0;
	}
}

Cut::~Cut() {
}

void Cut::loadSamples() {
	char buffer[1024];

	if ((_flags & kFlagSamplesLoaded) != 0) {
		return;
	}

	for (int i = 0; i < _eventCount; ++i) {
		CutEvent *event = &_events[i];

		switch (event->_type) {
		case kEventPlaySample:
		case kEventLoopSample:
			snprintf(buffer, sizeof(buffer), "%s.mp3", event->_text);
			event->_sample = _engine->_audioManager->loadSample(buffer, "sound", 1);
			break;

		case kEventStopSample:
			snprintf(buffer, sizeof(buffer), "%s.mp3", event->_text);
			event->_sample = _engine->_audioManager->findSample(buffer, 1);
			break;

		case kEventPlayText:
			event->_speechEntries = nullptr;
			_engine->_speech->getTextSample(event->_text, static_cast<uint8 *>(event->_buffer), &event->_speechEntries, 1);
			event->_sample = nullptr;
			break;

		default:
			break;
		}
	}

	_flags |= kFlagSamplesLoaded;
}

void Cut::unloadSamples() {
	char buffer[1024];

	if ((_flags & kFlagSamplesLoaded) == 0) {
		return;
	}

	for (int i = 0; i < _eventCount; ++i) {
		int eventType = _events[i]._type;

		if (eventType == kEventPlaySample || eventType == kEventLoopSample) {
			snprintf(buffer, sizeof(buffer), "%s.mp3", _events[i]._text);
			_engine->_audioManager->unloadSample(buffer, 1);
		} else if (eventType == kEventPlayText) {
			_engine->_speech->freeEntryList(_events[i]._speechEntries);
			_events[i]._speechEntries = nullptr;
		}
	}

	_flags &= ~kFlagSamplesLoaded;
}

int Cut::close(World *world) {
	unloadSamples();

	for (int i = 0; i < _eventCount; ++i) {
		if (_events[i]._type == kEventPlayText) {
			if (_eventCount >= kMaxEvents) {
				warning("Cut::close(): cut %s uses every event slot", _name);

				continue;
			}

			delete[] static_cast<char *>(_events[_eventCount]._buffer);
			_events[_eventCount]._buffer = nullptr;
		}
	}

	if (_bodySet) {
		delete _bodySet;
		_bodySet = nullptr;

		return 1;
	}

	return 0;
}

int Cut::parseEvents(void *source, int fromMemory) {
	DebugLog *debugLog = _engine->_debugLog;
	TextStream memoryStream(_engine->_textContext);
	TextStream *stream = &memoryStream;
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	bool finished = false;

	_eventCount = 0;
	_engine->_speech->trace("\n\n// CutScene %s\n", _name);
	_mode = kModeNormal;
	_flags = 0;

	if (fromMemory) {
		stream->openMemory(static_cast<const char *>(source), -1);
	} else {
		stream = static_cast<TextStream *>(source);
	}

	while (!finished && stream->getToken(token) >= 0) {
		if (scumm_stricmp(token, "normal") == 0) {
			_mode = kModeNormal;

			continue;
		}

		if (scumm_stricmp(token, "noskip") == 0) {
			_flags |= kFlagCode;

			continue;
		}

		if (scumm_stricmp(token, "open") == 0) {
			_flags |= kFlagCode;
			_mode = kModeOpen;

			continue;
		}

		if (scumm_stricmp(token, "End.") == 0) {
			finished = true;

			continue;
		}

		if (scumm_stricmp(token, "Begin") == 0) {
			continue;
		}

		if (!hasEventSlot(this)) {
			return 0;
		}

		CutEvent *event = &_events[_eventCount];

		if (scumm_stricmp(token, "play_text") == 0 || scumm_stricmp(token, "text") == 0) {
			_flags |= kFlagText;
			event->_type = kEventPlayText;
			stream->readInt(&event->_frame, 0);

			if (!readEventToken(_engine, stream, event->_text) || !readEventToken(_engine, stream, value)) {
				return 0;
			}

			size_t length = strlen(value);

			if (length) {
				char *text = new char[length + 50];

				Common::strlcpy(text, value, length + 50);
				event->_buffer = text;
			}

			_engine->_speech->registerText(event->_text, static_cast<char *>(event->_buffer));
			++_eventCount;
		} else if (scumm_stricmp(token, "stop_text") == 0) {
			event->_type = kEventStopText;
			stream->readInt(&event->_frame, 0);

			if (!readEventToken(_engine, stream, event->_text)) {
				return 0;
			}

			++_eventCount;
		} else if (scumm_stricmp(token, "fade_in") == 0) {
			event->_type = kEventFadeIn;
			stream->readInt(&event->_frame, 0);
			stream->readInt(&event->_param, 0);
			++_eventCount;
		} else if (scumm_stricmp(token, "fade_out") == 0) {
			event->_type = kEventFadeOut;
			stream->readInt(&event->_frame, 0);
			stream->readInt(&event->_param, 0);
			++_eventCount;
		} else if (scumm_stricmp(token, "play_sample") == 0 || scumm_stricmp(token, "sample") == 0) {
			_flags |= kFlagSamples;
			event->_type = kEventPlaySample;
			stream->readInt(&event->_frame, 0);

			if (!readEventToken(_engine, stream, event->_text)) {
				return 0;
			}

			if (!stream->readInt(&event->_param, 1)) {
				event->_param = 100;
			}

			++_eventCount;
		} else if (scumm_stricmp(token, "loop_sample") == 0) {
			_flags |= kFlagSamples;
			event->_type = kEventLoopSample;
			stream->readInt(&event->_frame, 0);

			if (!readEventToken(_engine, stream, event->_text)) {
				return 0;
			}

			if (!stream->readInt(&event->_param, 1)) {
				event->_param = 100;
			}

			++_eventCount;
		} else if (scumm_stricmp(token, "stop_sample") == 0) {
			event->_type = kEventStopSample;
			stream->readInt(&event->_frame, 0);

			if (!readEventToken(_engine, stream, event->_text)) {
				return 0;
			}

			++_eventCount;
		} else if (scumm_stricmp(token, "play_music") == 0 || scumm_stricmp(token, "music") == 0) {
			event->_type = kEventPlayMusic;
			stream->readInt(&event->_frame, 0);

			if (!readEventToken(_engine, stream, value)) {
				return 0;
			}

			Common::String path = Common::String::format("%s/music/%s", _engine->_gamePath, value);

			copyEventText(event->_text, sizeof(event->_text), path.c_str());

			if (!stream->readInt(&event->_param, 1)) {
				event->_param = defaultMusicVolume(_engine);
			}

			++_eventCount;
		} else if (scumm_stricmp(token, "set_music_volume") == 0 || scumm_stricmp(token, "music_volume") == 0) {
			event->_type = kEventMusicVolume;
			stream->readInt(&event->_frame, 0);

			if (!stream->readInt(&event->_param, 1)) {
				event->_param = defaultMusicVolume(_engine);
			}

			++_eventCount;
		} else if (scumm_stricmp(token, "set_envsound") == 0 || scumm_stricmp(token, "envsound") == 0) {
			event->_type = kEventEnvSound;
			stream->readInt(&event->_frame, 0);

			if (!readEventToken(_engine, stream, event->_text) || !readEventToken(_engine, stream, &event->_text[32])) {
				return 0;
			}

			stream->readInt(&event->_param, 0);
			++_eventCount;
		} else if (scumm_stricmp(token, "execute_code") == 0 || scumm_stricmp(token, "code") == 0) {
			_flags |= kFlagCode;
			event->_type = kEventCode;
			stream->readInt(&event->_frame, 0);
			event->_code.clear();

			if (!event->_code.compile(stream, &_engine->_world, nullptr, "end", 3)) {
				debugLog->fatalError("Error Compiling Code in file .cut");
			}

			++_eventCount;
		} else if (scumm_stricmp(token, "execute_code_render") == 0 || scumm_stricmp(token, "rcode") == 0) {
			_flags |= kFlagCode;
			event->_type = kEventRenderCode;
			stream->readInt(&event->_frame, 0);
			event->_code.clear();

			if (!event->_code.compile(stream, &_engine->_world, nullptr, "end", 3)) {
				debugLog->fatalError("Error Compiling Code in file .cut");
			}

			++_eventCount;
		} else {
			event->_type = kEventCamera;
			copyEventText(event->_text, sizeof(event->_text), token);
			stream->readInt(&event->_frame, 0);
			++_cameraEventCount;
			++_eventCount;
		}
	}

	return 1;
}

int Cut::load3d(World *world, char *path, int skipMask) {
	Scene *scene = world->_scene;

	scene->runScript("bodies_are_absolute");
	scene->runScript("bodies_are_locked");

	if (path) {
		_engine->_lucifer->setDataRoot(path);
	}

	if (!scene->loadData(_pathName, (char)skipMask)) {
		_engine->_debugLog->fatalError("Error Loading p3d&anj cutscene File %s", _name);
	}

	scene->runScript("LightsAreEnabled");

	return 1;
}

int Cut::attachExtraLinks(Cut *cut) {
	World *world = &cut->_engine->_world;
	int result = 0;

	for (int i = 0; i < World::kMaxOverrides && world->_overrideSubObjects[i].names[0][0]; ++i) {
		OverrideSubObject *record = &world->_overrideSubObjects[i];
		Common::String bodyName = Common::String::format("%s_%s", cut->_name, record->names[0]);
		Common::String childName = Common::String::format("%s_%s", cut->_name, record->names[1]);
		Entity *target = world->_scene->findEntity(record->names[3]);

		if (!target) {
			warning("Cut::attachExtraLinks(): entity %s does not exist", record->names[3]);
			result = i + 1;

			continue;
		}

		if (cut->_bodySet) {
			cut->_bodySet->beginIterate(0, 0);

			for (Entity *entity = cut->_bodySet->next(); entity; entity = cut->_bodySet->next()) {
				if (entity->_kind != kEntityKindLight && entity->_kind != kEntityKindCamera && scumm_stricmp(bodyName.c_str(), entity->getName()) == 0) {
					entity->setChildFlags(childName.c_str(), 4, 1);
					entity->attachChild(target, record->names[4], childName.c_str());
					world->_scene->showByName(record->names[4]);
					target->setChildFlags(record->names[4], 4, 0);
					target->setChildFlags(record->names[4], 2, 0);
				}
			}
		}

		result = i + 1;
	}

	return result;
}

void Cut::detachExtraLinks() {
	World *world = &g_engine->_world;

	for (int i = 0; i < World::kMaxOverrides && world->_overrideSubObjects[i].names[0][0]; ++i) {
		OverrideSubObject *record = &world->_overrideSubObjects[i];
		Entity *target = world->_scene->findEntity(record->names[3]);

		if (!target) {
			warning("Cut::detachExtraLinks(): entity %s does not exist", record->names[3]);

			continue;
		}

		target->reparentChild(target, record->names[4], record->names[5]);
		target->setChildFlags(record->names[4], 2, 0);
	}
}

void Cut::start(Cut *cut, ScriptInstruction *instr, int loop, int keepSpeech) {
	ZeroComicoEngine *engine = cut->_engine;
	World *world = instr->_world;
	Scene *scene = world->_scene;

	engine->_cutList->_starting = 1;
	engine->_lucifer->setTimeScale(0.0f);
	engine->_world._scene->resetParticles();
	engine->_world.setShadowQuality(0, 0);

	Character *character = engine->_world.findCharacter(nullptr);

	if (!keepSpeech) {
		character->stopSay();
	}

	engine->_audioManager->stopClassSounds(kSoundClassCutScene);
	cut->loadSamples();

	if (!cut->_bodySet) {
		warning("Cut::start(): cut %s has no bodies", cut->_name);
	} else {
		cut->_bodySet->beginIterate(0, 0);

		for (Entity *body = cut->_bodySet->next(); body; body = cut->_bodySet->next()) {
			body->setStateFlag(8, 0);
			body->setVisibility(4, 0);
			body->playAnim(0, loop);

			char *bodyName = body->getName();
			char *bareName = NamedNode::nameAfterPrefix(bodyName);

			scene->_entities.beginIterate(0, 0);

			for (Entity *other = scene->_entities.next(); other; other = scene->_entities.next()) {
				char *otherName = other->getName();

				if ((other->_cutFlags & kEntityCutBody) == 0 && other->testFlag(kEntityFlagReplaceable) && otherName != bodyName && scumm_stricmp(bareName, NamedNode::nameAfterPrefix(otherName)) == 0) {
					scene->hide(other);
					other->_cutFlags |= kEntityHiddenByCut;

					if (other == character->_entity) {
						cut->_hiddenEntity = other;
						cut->_replacementEntity = body;
					}
				}
			}

			scene->show(body, 1);

			if (body->_kind == kEntityKindCamera) {
				cut->_mainBody = body;
			}
		}
	}

	attachExtraLinks(cut);
	cut->_tick = 0;
	cut->_currentEvent = 0;
	engine->_cutRunningThisTick = 1;
	engine->_busyThisTick = 1;
	engine->_lucifer->setTimeScale(engine->_gameTick->_ticksPerSecond);
}

ScriptInstruction *Cut::run(Cut *cut, ScriptInstruction *instr, int repeat, int forceEnd) {
	ZeroComicoEngine *engine = cut->_engine;
	World *world = instr->_world;
	Character *character = engine->_world.findCharacter(nullptr);
	char command[1024];

	if (!cut) {
		warning("Cut::run(): cut scene does not exist");

		return instr->_next;
	}

	if (cut->_paused) {
		engine->_cutRunningThisTick = 1;
		engine->_busyThisTick = 1;
		engine->_runningCut = cut;

		if (repeat) {
			return instr;
		}

		return instr->_next;
	}

	if (cut->_tick < 0) {
		return instr;
	}

	if (!cut->_cameraEventCount && !cut->_tick) {
		Common::String pattern = Common::String::format("%s_*", cut->_name);
		Entity *camera = world->_scene->getEntitySet(pattern.c_str(), 1, 0, nullptr);

		if (camera) {
			if (world->_currentCameraMode != kCameraModeScripted) {
				engine->_scriptEngine->_savedCameraMode = world->_currentCameraMode;
			}

			world->_currentCameraEntity = camera;
			world->_scene->setCamera(camera);
			world->updateCamera(character, kCameraModeScripted);
		}
	}

	if (cut->_eventCount && cut->_currentEvent < Cut::kMaxEvents && cut->_tick == cut->_events[cut->_currentEvent]._frame) {
		bool eventsDone = false;

		while (!eventsDone) {
			CutEvent *event = &cut->_events[cut->_currentEvent];
			int loopFlag = 0;

			switch (event->_type) {
			case kEventCamera:
				if (scumm_stricmp(event->_text, "default") != 0) {
					if (world->_currentCameraMode != kCameraModeScripted) {
						engine->_scriptEngine->_savedCameraMode = world->_currentCameraMode;
					}

					world->_currentCameraEntity = world->_scene->findEntity(event->_text);
					world->_scene->setCamera(world->_currentCameraEntity);
					world->updateCamera(character, kCameraModeScripted);
				} else {
					world->_currentCameraMode = engine->_scriptEngine->_savedCameraMode;
				}

				break;

			case kEventPlaySample:
			case kEventLoopSample:
				if (event->_type == kEventLoopSample) {
					loopFlag = 1;
				}

				if (event->_sample) {
					event->_sample->stop();
					event->_sample->playPositioned(loopFlag, kSoundPlayClass, nullptr);
					event->_sample->setVolume((float)event->_param);
				}

				break;

			case kEventStopSample:
				if (event->_sample) {
					event->_sample->stop();
				}

				break;

			case kEventPlayText: {
				Character *speaker = static_cast<Character *>(world->_characters.find(event->_text));

				if (speaker && event->_buffer) {
					speaker->say(static_cast<char *>(event->_buffer), 0, 0);
				}

				break;
			}

			case kEventStopText: {
				Character *speaker = static_cast<Character *>(world->_characters.find(event->_text));

				if (speaker) {
					speaker->stopSay();
				}

				break;
			}

			case kEventFadeIn:
				snprintf(command, sizeof(command), "Master_Color 0 0 0 255");
				world->_scene->runScript(command);
				snprintf(command, sizeof(command), "Master_Color_Fade_In %d", event->_param);
				world->_scene->runScript(command);
				break;

			case kEventFadeOut:
				snprintf(command, sizeof(command), "Master_Color 255 255 255 255");
				world->_scene->runScript(command);
				snprintf(command, sizeof(command), "Master_Color_Fade_Out %d", event->_param);
				world->_scene->runScript(command);
				break;

			case kEventCode: {
				ScriptInstruction thread;

				thread._next = event->_code._first;
				engine->_scriptEngine->forkThread(&thread, engine->_scriptEngine->_normalThreads, event->_code._last);
				break;
			}

			case kEventRenderCode: {
				ScriptInstruction thread;

				thread._next = event->_code._first;
				engine->_scriptEngine->forkThread(&thread, engine->_scriptEngine->_renderThreads, event->_code._last);
				break;
			}

			case kEventPlayMusic:
				engine->_audioManager->setMusic(event->_text, (float)event->_param, 0);
				break;

			case kEventMusicVolume:
				engine->_audioManager->setMusic(nullptr, (float)event->_param, 0);
				break;

			case kEventEnvSound: {
				Room *room = static_cast<Room *>(world->_rooms.find(event->_text));

				if (room) {
					EnvSound *envSound = room->_soundSet.findEnvSound(&event->_text[32]);

					if (envSound) {
						envSound->setEnabled(event->_param);
					}
				}

				break;
			}

			default:
				break;
			}

			if (++cut->_currentEvent >= cut->_eventCount || cut->_currentEvent >= Cut::kMaxEvents || cut->_tick != cut->_events[cut->_currentEvent]._frame) {
				eventsDone = true;
			}
		}
	}

	++cut->_tick;
	engine->_cutRunningThisTick = 1;
	engine->_busyThisTick = 1;
	engine->_runningCut = cut;

	int skipped = 0;

	if (!engine->_cutList->_starting && cut->_mode != Cut::kModeOpen && engine->_skipPressed && (cut->_flags & Cut::kFlagCode) == 0) {
		skipped = 1;
		engine->_skipPressed = 0;
	}

	int animStatus = 0;

	if (cut->_mainBody) {
		animStatus = cut->_mainBody->getAnimStatus();
	} else {
		warning("Cut::run(): cut %s has no camera body", cut->_name);
	}

	if ((animStatus != kAnimStatusPlaying && animStatus != kAnimStatusLooping) || forceEnd || skipped) {
		engine->_lucifer->setTimeScale(0.0f);
		world->_currentCameraMode = engine->_scriptEngine->_savedCameraMode;

		if (cut->_bodySet) {
			cut->_bodySet->beginIterate(0, 0);
		}

		for (Entity *body = cut->_bodySet ? cut->_bodySet->next() : nullptr; body; body = cut->_bodySet->next()) {
			world->_scene->_entities.beginIterate(0, 0);

			for (Entity *other = world->_scene->_entities.next(); other; other = world->_scene->_entities.next()) {
				if ((other->_cutFlags & kEntityCutBody) == 0 && (other->_cutFlags & kEntityHiddenByCut) != 0) {
					other->_cutFlags &= ~kEntityHiddenByCut;

					if (cut->_mode == Cut::kModeNormal) {
						world->_scene->show(other, 1);
					} else if (cut->_mode == Cut::kModeOpen) {
						character->_room->_backgroundSet->removeEntity(other);

						for (NamedNode *node = character->_room->_incomingPortals._first; node; node = node->_next) {
							static_cast<EntitySet *>(node->_payload)->removeEntity(other);
						}
					}
				}
			}

			if (cut->_mode == Cut::kModeNormal) {
				world->_scene->hide(body);
			} else if (cut->_mode == Cut::kModeOpen) {
				if (body == cut->_replacementEntity) {
					world->_scene->show(cut->_hiddenEntity, 1);
					world->_scene->hide(body);
				} else if (body->testFlag(kEntityFlagLinked) && body->isLinkedTo(cut->_replacementEntity)) {
					world->_scene->hide(body);
				} else {
					character->_room->_backgroundSet->add(body);

					for (NamedNode *node = character->_room->_incomingPortals._first; node; node = node->_next) {
						static_cast<EntitySet *>(node->_payload)->add(body);
					}
				}
			}
		}

		if (cut->_mode == Cut::kModeNormal) {
			character->_pushing = 0;
		} else if (cut->_mode == Cut::kModeOpen) {
			character->setPlace(character->_room);
			character->_pushing = 0;
		}

		if (skipped) {
			snprintf(command, sizeof(command), "Master_Color 0 0 0 255");
			world->_scene->runScript(command);
			snprintf(command, sizeof(command), "Master_Color_Fade_In 25");
			world->_scene->runScript(command);
		}

		if ((cut->_flags & Cut::kFlagText) != 0) {
			world->stopAllSay();
			engine->_audioManager->stopClassSounds(kSoundClassSpeech);
			engine->_audioManager->stopClassSounds(kSoundClassCutScene);
		}

		Cut::detachExtraLinks();
		cut->unloadSamples();
		world->reapplyShadowQuality();
		engine->_lucifer->setTimeScale(engine->_gameTick->_ticksPerSecond);

		return instr->_next;
	}

	if (cut->_tick >= 1 && engine->_cutList->_starting == 1) {
		engine->_lucifer->setTimeScale(engine->_gameTick->_ticksPerSecond);
		engine->_cutList->_starting = 0;
	}

	if (repeat) {
		return instr;
	}

	return instr->_next;
}

CutList::CutList(ZeroComicoEngine *engine) : _engine(engine), _starting(0) {
}

int CutList::clear(World *world) {
	Cut *next;

	for (Cut *cut = static_cast<Cut *>(_list._first); cut; cut = next) {
		next = static_cast<Cut *>(cut->_next);
		cut->close(world);
		delete cut;
	}

	_list.clear();
	_list._count = 0;
	_list._first = nullptr;
	_list._last = nullptr;

	return 1;
}

int CutList::loadFile(World *world, char *source, int fromMemory, int loadNow) {
	Scene *scene = world->_scene;
	TextStream memoryStream(_engine->_textContext);
	TextStream *stream = &memoryStream;
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	bool longPrefix = false;
	bool finished = false;

	if (fromMemory) {
		stream->openMemory(source, -1);
	} else if (!stream->open(source)) {
		return _engine->_debugLog->logError("e3d: Cant open %s script!", source);
	}

	while (!finished && stream->getToken(token) >= 0) {
		if (scumm_stricmp(token, "End.") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "Begin") == 0) {
			continue;
		} else if (scumm_stricmp(token, "sub_mr") == 0) {
			longPrefix = false;
		} else if (scumm_stricmp(token, "sub_mrrr") == 0) {
			longPrefix = true;
		} else if (scumm_stricmp(token, "engine3d:") == 0 || scumm_stricmp(token, "script:") == 0) {
			stream->getToken(value);
			scene->runScript(value);
		} else {
			char fullName[256];
			char cutName[256];
			char prefix[256];

			Common::strlcpy(fullName, token, sizeof(fullName));

			size_t length = strlen(fullName);

			if (length && fullName[length - 1] == ':') {
				fullName[length - 1] = 0;
			}

			Common::strlcpy(cutName, fullName, sizeof(cutName));

			char *underscore = const_cast<char *>(TextStream::findSubstringNoCase(cutName, "_"));

			if (underscore) {
				*underscore = 0;
			}

			if (fullName[0] != 'd') {
				Common::strlcpy(prefix, cutName + 1, sizeof(prefix));
				prefix[longPrefix ? 4 : 2] = 0;

				Common::String command = Common::String::format("subprefix r%s_", prefix);

				scene->runScript(command.c_str());
			}

			Cut *cut = new Cut(_engine);

			_list.append(cut, cutName);
			Common::strlcpy(cut->_pathName, fullName, sizeof(cut->_pathName));
			cut->parseEvents(stream, 0);

			if (loadNow) {
				cut->load3d(world, nullptr, 0);
			}
		}
	}

	scene->runScript("unsubprefix");
	stream->close();

	return 1;
}

void CutList::afterLoad(World *world) {
	Scene *scene = world->_scene;

	for (NamedNode *node = _list._first; node; node = node->_next) {
		Cut *cut = static_cast<Cut *>(node);

		_engine->_progressCounter += 2;

		if (!cut->_bodySet) {
			Common::String pattern = Common::String::format("%s_*", cut->_name);
			Entity *camera = nullptr;

			cut->_bodySet = scene->newEntitySet(1, pattern.c_str(), "createdset", 0, 0);

			if (cut->_bodySet) {
				cut->_bodySet->beginIterate(0, 0);

				for (Entity *entity = cut->_bodySet->next(); entity; entity = cut->_bodySet->next()) {
					if (entity->_kind == kEntityKindLight && _engine->_verboseParsing) {
						_engine->_debugLog->logDebug("WARNING: Light %s in cut scene %s", entity->getName(), cut->_name);
					}

					if (entity->_kind == kEntityKindCamera) {
						camera = entity;
					}

					entity->_cutFlags = kEntityCutBody;
				}
			}

			int length = -1;

			if (camera) {
				length = camera->buildAnimTable(nullptr, nullptr, 0)->frameCount;
			}

			if (_engine->_verboseParsing) {
				_engine->_debugLog->logWarning("Cut: %s Lenght: %d", cut->_name, length);
			}
		}
	}
}

GameTick::GameTick(ZeroComicoEngine *owner) : _engine(owner), _ticksPerSecond(0.0f) {
}

void GameTick::cameraCallback(int argument) {
	ZeroComicoEngine *engine = g_engine;
	Character *mainCharacter = engine->_world._mainCharacter;

	if (!mainCharacter->_interfaceObject || !mainCharacter->_interfaceObject->_isOpen) {
		engine->_world.updateCamera(mainCharacter, -1);
	}
}

void GameTick::logicTickBeforeAnimation(int argument) {
	ZeroComicoEngine *engine = g_engine;
	World *world = &engine->_world;
	KeyInput *keyInput = engine->_keyInput;
	Character *mainCharacter = world->_mainCharacter;

	keyInput->readKeys(keyInput->_keyState, engine->_inputRecordMode);

	if ((keyInput->_keyState[keyInput->_actions[kKeyActionSkip]._scanCode] & kKeyDownMask) != 0 && !keyInput->_skipKeyWasDown) {
		engine->_skipPressed = 1;
	}

	keyInput->_skipKeyWasDown = keyInput->_keyState[keyInput->_actions[kKeyActionSkip]._scanCode] & kKeyDownMask;

	if (world->_menuInterface && world->_menuInterface->_isOpen == 1 && world->_menuInterface->_menuCode._first) {
		world->_menuInterface->_menuCode.run();
	}

	for (NamedNode *node = world->_characters._first; node; node = node->_next) {
		static_cast<Character *>(node)->_inMainRoomZone = 0;
	}

	for (NamedNode *portalNode = world->_currentRoom->_portals._first; portalNode; portalNode = portalNode->_next) {
		Portal *portal = static_cast<Portal *>(portalNode);

		for (NamedNode *node = world->_characters._first; node; node = node->_next) {
			Character *character = static_cast<Character *>(node);

			if (character->_room && scumm_stricmp(character->_room->_name, portal->_targetRoomName) == 0 && (character->_flags & kCharacterAliveFlag) != 0) {
				character->_inMainRoomZone = 1;
			}
		}
	}

	mainCharacter->updateControl();

	for (NamedNode *node = world->_characters._first; node; node = node->_next) {
		Character *character = static_cast<Character *>(node);

		if (character != mainCharacter) {
			character->updateControl();
			character->updateEnergy();
		}
	}

	mainCharacter->updateEnergy();
	engine->_display->onFrame();

	if (engine->_speechTestMode) {
		engine->_speech->updateTestMode();
	}

	engine->_audioManager->update(0);

	if (engine->_consoleEnabled) {
		engine->_console.handleKeys();
	}

	if ((!mainCharacter->_interfaceObject || !mainCharacter->_interfaceObject->_isOpen) && (!world->_menuInterface || !world->_menuInterface->_isOpen)) {
		engine->_scriptEngine->runNormalThreads();
		engine->_scriptEngine->runTriggerThreads();
	}

	if (world->_menuInterface && world->_menuInterface->_closeDelay > 0) {
		--world->_menuInterface->_closeDelay;
	}

	if (engine->_statusMessageFrames <= 0) {
		engine->_statusMessageFrames = 0;
	} else {
		--engine->_statusMessageFrames;
	}
}

void GameTick::emptyCallback(int argument) {
}

void GameTick::logicTickAfterAnimation(int argument) {
	ZeroComicoEngine *engine = g_engine;
	World *world = &engine->_world;
	KeyInput *keyInput = engine->_keyInput;
	Character *mainCharacter = world->_mainCharacter;
	int aggressiveCount = 0;

	if (!engine->_busyThisTick && !engine->_doorSequenceRunning) {
		engine->_lucifer->stepPhysics(world->_scene);
	}

	engine->_cutRunningPrevTick = engine->_cutRunningThisTick;
	engine->_cutRunningThisTick = 0;
	engine->_busyThisTick = 0;

	for (NamedNode *node = world->_characters._first; node; node = node->_next) {
		if (node != mainCharacter) {
			static_cast<Character *>(node)->startPushAway();
		}
	}

	mainCharacter->updateControlAfterAnimation();

	for (NamedNode *node = world->_characters._first; node; node = node->_next) {
		Character *character = static_cast<Character *>(node);

		if (character != mainCharacter) {
			character->updateControlAfterAnimation();
			aggressiveCount += character->_aggressive;
		}
	}

	engine->_audioManager->setCombatMusic(aggressiveCount != 0);
	engine->_saveManager->update();

	for (int i = 0; i < kKeyActionCount; ++i) {
		keyInput->_actions[i]._wasDown = (uint8)(keyInput->_keyState[keyInput->_actions[i]._scanCode] & kKeyDownMask);
	}
}

void GameTick::frame(World *gameWorld) {
	KeyInput *keyInput = _engine->_keyInput;
	Lucifer *lucifer = _engine->_lucifer;
	uint8 *keyState = keyInput->_keyState;
	KeyAction *keyActions = keyInput->_actions;

	if (keyInput->_gamePaused) {
		lucifer->setTimeScale(_ticksPerSecond);
		keyInput->readKeys(keyState, _engine->_inputRecordMode);
	} else {
		Character *player = gameWorld->_mainCharacter;

		gameWorld->_scene->makeCurrent();
		_engine->handleCameraKeys(gameWorld);

		if (lucifer->_enabled3D) {
			lucifer->beginFrame(0);
		}

		_engine->_display->resetFrameCounter();
		_engine->_skipPressed = 0;

		if (player->_interfaceObject && player->_interfaceObject->_isOpen) {
			_engine->_display->restoreFrame();
		}

		if (lucifer->_enabled3D) {
			lucifer->stepSceneTimed(logicTickBeforeAnimation, 0, logicTickAfterAnimation, 0, cameraCallback, 0, emptyCallback, 0);
		} else {
			cameraCallback(0);
			logicTickBeforeAnimation(0);
		}

		if (_engine->_fatalExitRequested) {
			return;
		}

		if ((!player->_interfaceObject || !player->_interfaceObject->_isOpen) && (!gameWorld->_menuInterface || !gameWorld->_menuInterface->_isOpen) && _engine->_portalsEnabled) {
			_engine->_cameraSystem->updateVisibleZones();
		}

		if (gameWorld->_shownFixedImage) {
			gameWorld->_shownFixedImage->blit(0);
		}

		if (lucifer->_enabled3D) {
			Vec3 origin(0.0f, 0.0f, 0.0f);

			lucifer->prepareView(gameWorld->_scene);
			gameWorld->updateLightsOnTop(gameWorld->_currentRoom, origin);
			lucifer->drawBackPixmaps(gameWorld->_scene);
			lucifer->drawScene(gameWorld->_scene);
			lucifer->drawFrontPixmaps(gameWorld->_scene);
			lucifer->endScene();
		} else {
			lucifer->drawBackPixmaps(gameWorld->_scene);
			lucifer->drawFrontPixmaps(gameWorld->_scene);

			if (gameWorld->_shownFixedImage) {
				lucifer->endScene();
			}
		}

		if ((keyState[kKeyInfo] & kKeyDownMask) != 0) {
			char imageName[16];

			Common::strlcpy(imageName, "info.bmp", sizeof(imageName));
			_engine->_imageList.find(imageName);
			GameImage::drawNamedImage(imageName);
		}

		if (gameWorld->_menuInterface && gameWorld->_menuInterface->_snapshotBindPending) {
			MenuInterface::bindSnapshotOverlays();
			gameWorld->_menuInterface->_snapshotBindPending = 0;
		}

		if (gameWorld->_menuInterface && !gameWorld->_menuInterface->_disabled && (!player->_interfaceObject || !player->_interfaceObject->_isOpen) && !keyInput->_interfaceKeyWasDown) {
			bool menuKeyDown = (keyState[keyActions[kKeyActionInterface]._scanCode] & kKeyDownMask) != 0;

			if (menuKeyDown && gameWorld->_menuInterface->_isOpen == 1 && !_engine->_busyThisTick && _engine->_ifEscVariable) {
				_engine->writeConfig();
				_engine->_ifEscVariable->_value = 1.0f;
			}

			float menuVariable = 0.0f;

			if (_engine->_ifMenuIfaceVariable) {
				menuVariable = _engine->_ifMenuIfaceVariable->_value;
			} else {
				warning("GameTick::frame(): the menu interface variable does not exist");
			}

			bool menuOpen = player->_state != kStateOperating && !player->_currentDialog && !_engine->_cutRunningPrevTick && _engine->_portalsEnabled == 1 && !_engine->_combatMusicActive;
			bool menuRequested = menuKeyDown && !gameWorld->_menuInterface->_isOpen && !_engine->_busyThisTick;

			if ((menuVariable != 0.0f || menuOpen) && (menuVariable != 0.0f || menuRequested)) {
				if (gameWorld->_menuInterface->_menuCode._first) {
					gameWorld->stopAllSay();
					gameWorld->_menuInterface->_isOpen = 1;
					MenuInterface::bindSnapshotOverlays();
				}

				if (_engine->_ifEscVariable) {
					_engine->_ifEscVariable->_value = 0.0f;
				}
			}
		}

		keyInput->_interfaceKeyWasDown = keyState[keyActions[kKeyActionInterface]._scanCode] & kKeyDownMask;
	}

	keyInput->endFrame();

	if ((keyState[kKeyPause] & kKeyDownMask) != 0 && !keyInput->_pauseKeyWasDown) {
		if (keyInput->_gamePaused == 1) {
			lucifer->setTimeScale(_ticksPerSecond);
			keyInput->_gamePaused = 0;
		} else {
			keyInput->_gamePaused = 1;
		}
	}

	keyInput->_pauseKeyWasDown = keyState[kKeyPause] & kKeyDownMask;

	if ((keyState[kKeySnapshot] & kKeyDownMask) != 0 && !keyInput->_snapshotKeyWasDown) {
		lucifer->setTimeScale(0.0f);
		g_system->saveScreenshot();
		lucifer->setTimeScale(_ticksPerSecond);
	}

	keyInput->_snapshotKeyWasDown = keyState[kKeySnapshot] & kKeyDownMask;

	if (!keyInput->_gamePaused) {
		gameWorld->runFrameScripts();
		lucifer->endFrame();
	}
}

} // End of namespace ZeroComico

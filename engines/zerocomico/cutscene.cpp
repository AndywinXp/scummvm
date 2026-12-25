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

namespace {

const int kCameraFieldOfView = 1111490560;
const int kKeyDownMask = 0x80;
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

bool hasEventSlot(Cut *cut) {
	if (cut->eventCount >= Cut::kMaxEvents) {
		warning("Cut::parseEvents(): cut %s has more than %d events", cut->name, (int)Cut::kMaxEvents);

		return false;
	}

	return true;
}

void copyEventText(char *destination, uint32 size, const char *source) {
	if (strlen(source) >= size) {
		warning("Cut::parseEvents(): text '%s' does not fit in %u bytes", source, size);
	}

	Common::strlcpy(destination, source, size);
}

int defaultMusicVolume() {
	return (int)(int64)g_engine->audioManager->classVolumeDefault[0];
}

bool readEventToken(TextStream *stream, char *buffer) {
	int32 result = stream->getToken(buffer);

	if (result < 0) {
		g_engine->debugLog->logError("Errore nel parsing %d", result);

		return false;
	}

	return true;
}

} // End of anonymous namespace

CameraSystem::CameraSystem(ZeroComicoEngine *owner) : engine(owner), spotCameraPreviousValid(false), orbitCameraAngle(0.0f) {
}

int CameraSystem::updateVisibleZones() {
	World *world = &engine->world;
	Scene *scene = world->scene;
	Vec3 cameraPosition;
	Vec3 eye;
	Vec3 target;
	Vec3 fieldOfView;
	bool changed = false;

	if (!world->currentCameraEntity) {
		return 1;
	}

	world->currentCameraEntity->getVector(&cameraPosition, 0);

	for (NamedNode *node = world->currentRoom->portals.first; node; node = node->next) {
		Portal *portal = static_cast<Portal *>(node);

		world->currentCameraEntity->getVector(&eye, 0);
		world->currentCameraEntity->getVector(&target, 1);
		world->currentCameraEntity->getVector(&fieldOfView, 7);
		portal->unk78 = portal->isVisibleFrom(eye.x, eye.y, eye.z, target.x, target.y, target.z, fieldOfView.x);

		if (portal->unk78) {
			if (!portal->crossed) {
				changed = true;
				portal->crossed = 1;
			}
		} else if (portal->crossed) {
			changed = true;
			portal->crossed = 0;
		}
	}

	if (changed) {
		scene->resetTransient();
		world->enterRoom(world->currentRoom, 1);

		for (NamedNode *node = world->currentRoom->portals.first; node; node = node->next) {
			Portal *portal = static_cast<Portal *>(node);

			if (portal->crossed) {
				scene->showSet(portal->set);

				for (NamedNode *other = world->characters.first; other; other = other->next) {
					Character *character = static_cast<Character *>(other);

					if (character->room && scumm_stricmp(character->room->name, portal->targetRoomName) == 0 && (character->flags & kCharacterAliveFlag) != 0) {
						scene->show(character->entity, 1);
					}
				}
			}
		}
	}

	return 1;
}

void CameraSystem::spotCameraStep(void *userData, float *, float *, float *matrix, float *, int, int) {
	Interface *inventoryInterface = static_cast<Interface *>(userData);
	Matrix3 rotation;

	rotation.fromEuler(0.0f, inventoryInterface->startAngle, 0.0f);
	reinterpret_cast<Matrix3 *>(matrix)->multiply(reinterpret_cast<Matrix3 *>(matrix), &rotation);
}

void CameraSystem::orbitCameraStep(void *userData, float *, float *parentPosition, float *matrix, float *position, int, int) {
	CameraSystem *cameraSystem = g_engine->cameraSystem;
	GameObject *object = static_cast<GameObject *>(userData);
	Vec3 scaled;
	Matrix3 scaling;
	Matrix3 rotation;

	if (parentPosition) {
		position[0] = parentPosition[0];
		position[1] = parentPosition[1];
		position[2] = parentPosition[2];
	}

	Vec3::scale(&scaled, &object->size, 1000.0f);
	scaling.setDiagonal(scaled.x, scaled.y, scaled.z);
	rotation.fromEuler(-cameraSystem->orbitCameraAngle, cameraSystem->orbitCameraAngle, -cameraSystem->orbitCameraAngle);
	scaling.multiply(&scaling, &rotation);
	reinterpret_cast<Matrix3 *>(matrix)->multiply(reinterpret_cast<Matrix3 *>(matrix), &scaling);
	cameraSystem->orbitCameraAngle = (float)((double)cameraSystem->orbitCameraAngle + 0.005235987755982988);
}

CutEvent::CutEvent() : type(0), param(0), speechEntries(nullptr), sample(nullptr), frame(0), buffer(nullptr) {
	text[0] = 0;
}

CutEvent::~CutEvent() {
	if (buffer) {
		delete[] static_cast<char *>(buffer);
		buffer = nullptr;
	}
}

Cut::Cut() : mode(kModeNormal), flags(0), currentEvent(0), eventCount(0), tick(0), unk40(0), cameraEventCount(0), paused(0), bodySet(nullptr), mainBody(nullptr), hiddenEntity(nullptr), replacementEntity(nullptr) {
	memset(unk205C, 0, sizeof(unk205C));
	pathName[0] = 0;

	for (int i = 0; i < kMaxEvents; ++i) {
		events[i].type = 0;
		memset(events[i].text, 0, sizeof(events[i].text));
		events[i].param = 0;
		events[i].speechEntries = nullptr;
		events[i].sample = nullptr;
		events[i].frame = 0;
		events[i].buffer = nullptr;
		events[i].code.waitCounter = 0;
		events[i].code.compileId = 0;
		events[i].code.type = 0;
	}
}

Cut::~Cut() {
}

void Cut::loadSamples(World *) {
	ZeroComicoEngine *engine = g_engine;
	char buffer[1024];

	if ((flags & kFlagSamplesLoaded) != 0) {
		return;
	}

	for (int i = 0; i < eventCount; ++i) {
		CutEvent *event = &events[i];

		switch (event->type) {
		case kEventPlaySample:
		case kEventLoopSample:
			snprintf(buffer, sizeof(buffer), "%s.mp3", event->text);
			event->sample = engine->audioManager->loadSample(buffer, "sound", 1);
			break;

		case kEventStopSample:
			snprintf(buffer, sizeof(buffer), "%s.mp3", event->text);
			event->sample = engine->audioManager->findSample(buffer, 1);
			break;

		case kEventPlayText:
			event->speechEntries = nullptr;
			engine->speech->getTextSample(event->text, static_cast<uint8 *>(event->buffer), &event->speechEntries, 1);
			event->sample = nullptr;
			break;

		default:
			break;
		}
	}

	flags |= kFlagSamplesLoaded;
}

void Cut::unloadSamples(World *) {
	ZeroComicoEngine *engine = g_engine;
	char buffer[1024];

	if ((flags & kFlagSamplesLoaded) == 0) {
		return;
	}

	for (int i = 0; i < eventCount; ++i) {
		int eventType = events[i].type;

		if (eventType == kEventPlaySample || eventType == kEventLoopSample) {
			snprintf(buffer, sizeof(buffer), "%s.mp3", events[i].text);
			engine->audioManager->unloadSample(buffer, 1);
		} else if (eventType == kEventPlayText) {
			engine->speech->freeEntryList(events[i].speechEntries);
			events[i].speechEntries = nullptr;
		}
	}

	flags &= ~kFlagSamplesLoaded;
}

int Cut::close(World *world) {
	unloadSamples(world);

	for (int i = 0; i < eventCount; ++i) {
		if (events[i].type == kEventPlayText) {
			if (eventCount >= kMaxEvents) {
				warning("Cut::close(): cut %s uses every event slot", name);

				continue;
			}

			delete[] static_cast<char *>(events[eventCount].buffer);
			events[eventCount].buffer = nullptr;
		}
	}

	if (bodySet) {
		delete bodySet;
		bodySet = nullptr;

		return 1;
	}

	return 0;
}

int Cut::parseEvents(void *source, int fromMemory) {
	ZeroComicoEngine *engine = g_engine;
	DebugLog *debugLog = engine->debugLog;
	TextStream memoryStream(engine->textContext);
	TextStream *stream = &memoryStream;
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	bool finished = false;

	eventCount = 0;
	unk40 = 0;
	engine->speech->trace("\n\n// CutScene %s\n", name);
	mode = kModeNormal;
	flags = 0;

	if (fromMemory) {
		stream->openMemory(static_cast<const char *>(source), -1);
	} else {
		stream = static_cast<TextStream *>(source);
	}

	while (!finished && stream->getToken(token) >= 0) {
		if (scumm_stricmp(token, "normal") == 0) {
			mode = kModeNormal;

			continue;
		}

		if (scumm_stricmp(token, "noskip") == 0) {
			flags |= kFlagCode;

			continue;
		}

		if (scumm_stricmp(token, "open") == 0) {
			flags |= kFlagCode;
			mode = kModeOpen;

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

		CutEvent *event = &events[eventCount];

		if (scumm_stricmp(token, "play_text") == 0 || scumm_stricmp(token, "text") == 0) {
			flags |= kFlagText;
			event->type = kEventPlayText;
			stream->readInt(&event->frame, 0);

			if (!readEventToken(stream, event->text) || !readEventToken(stream, value)) {
				return 0;
			}

			size_t length = strlen(value);

			if (length) {
				char *text = new char[length + 50];

				Common::strlcpy(text, value, length + 50);
				event->buffer = text;
			}

			engine->speech->registerText(event->text, static_cast<char *>(event->buffer));
			++eventCount;
		} else if (scumm_stricmp(token, "stop_text") == 0) {
			event->type = kEventStopText;
			stream->readInt(&event->frame, 0);

			if (!readEventToken(stream, event->text)) {
				return 0;
			}

			++eventCount;
		} else if (scumm_stricmp(token, "fade_in") == 0) {
			event->type = kEventFadeIn;
			stream->readInt(&event->frame, 0);
			stream->readInt(&event->param, 0);
			++eventCount;
		} else if (scumm_stricmp(token, "fade_out") == 0) {
			event->type = kEventFadeOut;
			stream->readInt(&event->frame, 0);
			stream->readInt(&event->param, 0);
			++eventCount;
		} else if (scumm_stricmp(token, "play_sample") == 0 || scumm_stricmp(token, "sample") == 0) {
			flags |= kFlagSamples;
			event->type = kEventPlaySample;
			stream->readInt(&event->frame, 0);

			if (!readEventToken(stream, event->text)) {
				return 0;
			}

			if (!stream->readInt(&event->param, 1)) {
				event->param = 100;
			}

			++eventCount;
		} else if (scumm_stricmp(token, "loop_sample") == 0) {
			flags |= kFlagSamples;
			event->type = kEventLoopSample;
			stream->readInt(&event->frame, 0);

			if (!readEventToken(stream, event->text)) {
				return 0;
			}

			if (!stream->readInt(&event->param, 1)) {
				event->param = 100;
			}

			++eventCount;
		} else if (scumm_stricmp(token, "stop_sample") == 0) {
			event->type = kEventStopSample;
			stream->readInt(&event->frame, 0);

			if (!readEventToken(stream, event->text)) {
				return 0;
			}

			++eventCount;
		} else if (scumm_stricmp(token, "play_music") == 0 || scumm_stricmp(token, "music") == 0) {
			event->type = kEventPlayMusic;
			stream->readInt(&event->frame, 0);

			if (!readEventToken(stream, value)) {
				return 0;
			}

			Common::String path = Common::String::format("%s/music/%s", engine->gamePath, value);

			copyEventText(event->text, sizeof(event->text), path.c_str());

			if (!stream->readInt(&event->param, 1)) {
				event->param = defaultMusicVolume();
			}

			++eventCount;
		} else if (scumm_stricmp(token, "set_music_volume") == 0 || scumm_stricmp(token, "music_volume") == 0) {
			event->type = kEventMusicVolume;
			stream->readInt(&event->frame, 0);

			if (!stream->readInt(&event->param, 1)) {
				event->param = defaultMusicVolume();
			}

			++eventCount;
		} else if (scumm_stricmp(token, "set_envsound") == 0 || scumm_stricmp(token, "envsound") == 0) {
			event->type = kEventEnvSound;
			stream->readInt(&event->frame, 0);

			if (!readEventToken(stream, event->text) || !readEventToken(stream, &event->text[32])) {
				return 0;
			}

			stream->readInt(&event->param, 0);
			++eventCount;
		} else if (scumm_stricmp(token, "execute_code") == 0 || scumm_stricmp(token, "code") == 0) {
			flags |= kFlagCode;
			event->type = kEventCode;
			stream->readInt(&event->frame, 0);
			event->code.clear();

			if (!event->code.compile(stream, &engine->world, nullptr, "end", 3)) {
				debugLog->fatalError("Error Compiling Code in file .cut");
			}

			++eventCount;
		} else if (scumm_stricmp(token, "execute_code_render") == 0 || scumm_stricmp(token, "rcode") == 0) {
			flags |= kFlagCode;
			event->type = kEventRenderCode;
			stream->readInt(&event->frame, 0);
			event->code.clear();

			if (!event->code.compile(stream, &engine->world, nullptr, "end", 3)) {
				debugLog->fatalError("Error Compiling Code in file .cut");
			}

			++eventCount;
		} else {
			event->type = kEventCamera;
			copyEventText(event->text, sizeof(event->text), token);
			stream->readInt(&event->frame, 0);
			++cameraEventCount;
			++eventCount;
		}
	}

	return 1;
}

int Cut::load3d(World *world, char *path, int skipMask) {
	Scene *scene = world->scene;

	scene->runScript("bodies_are_absolute", 0);
	scene->runScript("bodies_are_locked", 0);

	if (path) {
		g_engine->lucifer->setDataRoot(path);
	}

	if (!scene->loadData(pathName, (char)skipMask)) {
		g_engine->debugLog->fatalError("Error Loading p3d&anj cutscene File %s", name);
	}

	scene->runScript("LightsAreEnabled", 0);

	return 1;
}

int Cut::attachExtraLinks(Cut *cut) {
	World *world = &g_engine->world;
	int result = 0;

	for (int i = 0; i < World::kMaxOverrides && world->overrideSubObjects[i].names[0][0]; ++i) {
		OverrideSubObject *record = &world->overrideSubObjects[i];
		Common::String bodyName = Common::String::format("%s_%s", cut->name, record->names[0]);
		Common::String childName = Common::String::format("%s_%s", cut->name, record->names[1]);
		Entity *target = world->scene->findEntity(record->names[3]);

		if (!target) {
			warning("Cut::attachExtraLinks(): entity %s does not exist", record->names[3]);
			result = i + 1;

			continue;
		}

		if (cut->bodySet) {
			cut->bodySet->beginIterate(0, 0);

			for (Entity *entity = cut->bodySet->next(); entity; entity = cut->bodySet->next()) {
				if (entity->kind != kEntityKindLight && entity->kind != kEntityKindCamera && scumm_stricmp(bodyName.c_str(), entity->getName()) == 0) {
					entity->setChildFlags(childName.c_str(), 4, 1);
					entity->attachChild(target, record->names[4], childName.c_str());
					world->scene->showByName(record->names[4]);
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
	World *world = &g_engine->world;

	for (int i = 0; i < World::kMaxOverrides && world->overrideSubObjects[i].names[0][0]; ++i) {
		OverrideSubObject *record = &world->overrideSubObjects[i];
		Entity *target = world->scene->findEntity(record->names[3]);

		if (!target) {
			warning("Cut::detachExtraLinks(): entity %s does not exist", record->names[3]);

			continue;
		}

		target->reparentChild(target, record->names[4], record->names[5]);
		target->setChildFlags(record->names[4], 2, 0);
	}
}

void Cut::start(Cut *cut, ScriptInstruction *instr, int loop, int keepSpeech) {
	ZeroComicoEngine *engine = g_engine;
	World *world = instr->world;
	Scene *scene = world->scene;

	engine->cutList->starting = 1;
	engine->lucifer->setTimeScale(0.0f);
	engine->world.scene->resetParticles();
	engine->world.setShadowQuality(0, 0);

	Character *character = engine->world.findCharacter(nullptr);

	if (!keepSpeech) {
		character->stopSay();
	}

	engine->audioManager->stopClassSounds(kSoundClassCutScene);
	cut->loadSamples(world);

	if (!cut->bodySet) {
		warning("Cut::start(): cut %s has no bodies", cut->name);
	} else {
		cut->bodySet->beginIterate(0, 0);

		for (Entity *body = cut->bodySet->next(); body; body = cut->bodySet->next()) {
			body->setStateFlag(8, 0);
			body->setVisibility(4, 0);
			body->playAnim(0, loop);

			char *bodyName = body->getName();
			char *bareName = NamedNode::nameAfterPrefix(bodyName);

			scene->entities.beginIterate(0, 0);

			for (Entity *other = scene->entities.next(); other; other = scene->entities.next()) {
				char *otherName = other->getName();

				if ((other->unk20 & kEntityCutBody) == 0 && other->testFlag(kEntityFlagReplaceable) && otherName != bodyName && scumm_stricmp(bareName, NamedNode::nameAfterPrefix(otherName)) == 0) {
					scene->hide(other);
					other->unk20 |= kEntityHiddenByCut;

					if (other == character->entity) {
						cut->hiddenEntity = other;
						cut->replacementEntity = body;
					}
				}
			}

			scene->show(body, 1);

			if (body->kind == kEntityKindCamera) {
				cut->mainBody = body;
			}
		}
	}

	attachExtraLinks(cut);
	cut->tick = 0;
	cut->currentEvent = 0;
	engine->cutRunningThisTick = 1;
	engine->busyThisTick = 1;
	engine->lucifer->setTimeScale(engine->gameTick->ticksPerSecond);
}

ScriptInstruction *Cut::run(Cut *cut, ScriptInstruction *instr, int repeat, int forceEnd) {
	ZeroComicoEngine *engine = g_engine;
	World *world = instr->world;
	Character *character = engine->world.findCharacter(nullptr);
	char command[1024];

	if (!cut) {
		warning("Cut::run(): cut scene does not exist");

		return instr->next;
	}

	if (cut->paused) {
		engine->cutRunningThisTick = 1;
		engine->busyThisTick = 1;
		engine->runningCut = cut;

		if (repeat) {
			return instr;
		}

		return instr->next;
	}

	if (cut->tick < 0) {
		return instr;
	}

	if (!cut->cameraEventCount && !cut->tick) {
		Common::String pattern = Common::String::format("%s_*", cut->name);
		Entity *camera = world->scene->getEntitySet(pattern.c_str(), 1, 0, nullptr);

		if (camera) {
			if (world->currentCameraMode != kCameraModeScripted) {
				engine->scriptEngine->savedCameraMode = world->currentCameraMode;
			}

			world->currentCameraEntity = camera;
			world->scene->setCamera(camera, kCameraFieldOfView);
			world->updateCamera(character, kCameraModeScripted);
		}
	}

	if (cut->eventCount && cut->currentEvent < Cut::kMaxEvents && cut->tick == cut->events[cut->currentEvent].frame) {
		bool eventsDone = false;

		while (!eventsDone) {
			CutEvent *event = &cut->events[cut->currentEvent];
			int loopFlag = 0;

			switch (event->type) {
			case kEventCamera:
				if (scumm_stricmp(event->text, "default") != 0) {
					if (world->currentCameraMode != kCameraModeScripted) {
						engine->scriptEngine->savedCameraMode = world->currentCameraMode;
					}

					world->currentCameraEntity = world->scene->findEntity(event->text);
					world->scene->setCamera(world->currentCameraEntity, kCameraFieldOfView);
					world->updateCamera(character, kCameraModeScripted);
				} else {
					world->currentCameraMode = engine->scriptEngine->savedCameraMode;
				}

				break;

			case kEventPlaySample:
			case kEventLoopSample:
				if (event->type == kEventLoopSample) {
					loopFlag = 1;
				}

				if (event->sample) {
					event->sample->stop();
					event->sample->playPositioned(loopFlag, kSoundPlayClass, nullptr);
					event->sample->setVolume((float)event->param);
				}

				break;

			case kEventStopSample:
				if (event->sample) {
					event->sample->stop();
				}

				break;

			case kEventPlayText: {
				Character *speaker = static_cast<Character *>(world->characters.find(event->text));

				if (speaker && event->buffer) {
					speaker->say(static_cast<char *>(event->buffer), 0, 0, 0);
				}

				break;
			}

			case kEventStopText: {
				Character *speaker = static_cast<Character *>(world->characters.find(event->text));

				if (speaker) {
					speaker->stopSay();
				}

				break;
			}

			case kEventFadeIn:
				snprintf(command, sizeof(command), "Master_Color 0 0 0 255");
				world->scene->runScript(command, 0);
				snprintf(command, sizeof(command), "Master_Color_Fade_In %d", event->param);
				world->scene->runScript(command, 0);
				break;

			case kEventFadeOut:
				snprintf(command, sizeof(command), "Master_Color 255 255 255 255");
				world->scene->runScript(command, 0);
				snprintf(command, sizeof(command), "Master_Color_Fade_Out %d", event->param);
				world->scene->runScript(command, 0);
				break;

			case kEventCode: {
				ScriptInstruction thread;

				thread.next = event->code.first;
				engine->scriptEngine->forkThread(&thread, engine->scriptEngine->normalThreads, event->code.last);
				break;
			}

			case kEventRenderCode: {
				ScriptInstruction thread;

				thread.next = event->code.first;
				engine->scriptEngine->forkThread(&thread, engine->scriptEngine->renderThreads, event->code.last);
				break;
			}

			case kEventPlayMusic:
				engine->audioManager->setMusic(event->text, (float)event->param, 0);
				break;

			case kEventMusicVolume:
				engine->audioManager->setMusic(nullptr, (float)event->param, 0);
				break;

			case kEventEnvSound: {
				Room *room = static_cast<Room *>(world->rooms.find(event->text));

				if (room) {
					EnvSound *envSound = room->soundSet.findEnvSound(&event->text[32]);

					if (envSound) {
						envSound->setEnabled(event->param);
					}
				}

				break;
			}

			default:
				break;
			}

			if (++cut->currentEvent >= cut->eventCount || cut->currentEvent >= Cut::kMaxEvents || cut->tick != cut->events[cut->currentEvent].frame) {
				eventsDone = true;
			}
		}
	}

	++cut->tick;
	engine->cutRunningThisTick = 1;
	engine->busyThisTick = 1;
	engine->runningCut = cut;

	int skipped = 0;

	if (!engine->cutList->starting && cut->mode != Cut::kModeOpen && engine->skipPressed && (cut->flags & Cut::kFlagCode) == 0) {
		skipped = 1;
		engine->skipPressed = 0;
	}

	int animStatus = 0;

	if (cut->mainBody) {
		animStatus = cut->mainBody->getAnimStatus();
	} else {
		warning("Cut::run(): cut %s has no camera body", cut->name);
	}

	if ((animStatus != kAnimStatusPlaying && animStatus != kAnimStatusLooping) || forceEnd || skipped) {
		engine->lucifer->setTimeScale(0.0f);
		world->currentCameraMode = engine->scriptEngine->savedCameraMode;

		if (cut->bodySet) {
			cut->bodySet->beginIterate(0, 0);
		}

		for (Entity *body = cut->bodySet ? cut->bodySet->next() : nullptr; body; body = cut->bodySet->next()) {
			world->scene->entities.beginIterate(0, 0);

			for (Entity *other = world->scene->entities.next(); other; other = world->scene->entities.next()) {
				if ((other->unk20 & kEntityCutBody) == 0 && (other->unk20 & kEntityHiddenByCut) != 0) {
					other->unk20 &= ~kEntityHiddenByCut;

					if (cut->mode == Cut::kModeNormal) {
						world->scene->show(other, 1);
					} else if (cut->mode == Cut::kModeOpen) {
						character->room->backgroundSet->removeEntity(other);

						for (NamedNode *node = character->room->unk44.first; node; node = node->next) {
							static_cast<EntitySet *>(node->payload)->removeEntity(other);
						}
					}
				}
			}

			if (cut->mode == Cut::kModeNormal) {
				world->scene->hide(body);
			} else if (cut->mode == Cut::kModeOpen) {
				if (body == cut->replacementEntity) {
					world->scene->show(cut->hiddenEntity, 1);
					world->scene->hide(body);
				} else if (body->testFlag(kEntityFlagLinked) && body->isLinkedTo(cut->replacementEntity)) {
					world->scene->hide(body);
				} else {
					character->room->backgroundSet->add(body);

					for (NamedNode *node = character->room->unk44.first; node; node = node->next) {
						static_cast<EntitySet *>(node->payload)->add(body);
					}
				}
			}
		}

		if (cut->mode == Cut::kModeNormal) {
			character->pushing = 0;
		} else if (cut->mode == Cut::kModeOpen) {
			character->setPlace(character->room);
			character->pushing = 0;
		}

		if (skipped) {
			snprintf(command, sizeof(command), "Master_Color 0 0 0 255");
			world->scene->runScript(command, 0);
			snprintf(command, sizeof(command), "Master_Color_Fade_In 25");
			world->scene->runScript(command, 0);
		}

		if ((cut->flags & Cut::kFlagText) != 0) {
			world->stopAllSay();
			engine->audioManager->stopClassSounds(kSoundClassSpeech);
			engine->audioManager->stopClassSounds(kSoundClassCutScene);
		}

		Cut::detachExtraLinks();
		cut->unloadSamples(world);
		world->reapplyShadowQuality();
		engine->lucifer->setTimeScale(engine->gameTick->ticksPerSecond);

		return instr->next;
	}

	if (cut->tick >= 1 && engine->cutList->starting == 1) {
		engine->lucifer->setTimeScale(engine->gameTick->ticksPerSecond);
		engine->cutList->starting = 0;
	}

	if (repeat) {
		return instr;
	}

	return instr->next;
}

CutList::CutList() : starting(0) {
}

int CutList::clear(World *world) {
	Cut *next;

	for (Cut *cut = static_cast<Cut *>(list.first); cut; cut = next) {
		next = static_cast<Cut *>(cut->next);
		cut->close(world);
		delete cut;
	}

	list.clear();
	list.count = 0;
	list.unk4 = 0;
	list.first = nullptr;
	list.last = nullptr;
	list.buffer = nullptr;

	return 1;
}

int CutList::loadFile(World *world, char *source, int fromMemory, int loadNow) {
	ZeroComicoEngine *engine = g_engine;
	Scene *scene = world->scene;
	TextStream memoryStream(engine->textContext);
	TextStream *stream = &memoryStream;
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	bool longPrefix = false;
	bool finished = false;

	if (fromMemory) {
		stream->openMemory(source, -1);
	} else if (!stream->open(source)) {
		return engine->debugLog->logError("e3d: Cant open %s script!", source);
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
			scene->runScript(value, 0);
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

				scene->runScript(command.c_str(), 0);
			}

			Cut *cut = new Cut();

			list.append(cut, cutName);
			Common::strlcpy(cut->pathName, fullName, sizeof(cut->pathName));
			cut->parseEvents(stream, 0);

			if (loadNow) {
				cut->load3d(world, nullptr, 0);
			}
		}
	}

	scene->runScript("unsubprefix", 0);
	stream->close();

	return 1;
}

void CutList::afterLoad(World *world) {
	ZeroComicoEngine *engine = g_engine;
	Scene *scene = world->scene;

	for (NamedNode *node = list.first; node; node = node->next) {
		Cut *cut = static_cast<Cut *>(node);

		engine->progressCounter += 2;

		if (!cut->bodySet) {
			Common::String pattern = Common::String::format("%s_*", cut->name);
			Entity *camera = nullptr;

			cut->bodySet = scene->newEntitySet(1, pattern.c_str(), "createdset", 0, 0);

			if (cut->bodySet) {
				cut->bodySet->beginIterate(0, 0);

				for (Entity *entity = cut->bodySet->next(); entity; entity = cut->bodySet->next()) {
					if (entity->kind == kEntityKindLight && engine->verboseParsing) {
						engine->debugLog->logDebug("WARNING: Light %s in cut scene %s", entity->getName(), cut->name);
					}

					if (entity->kind == kEntityKindCamera) {
						camera = entity;
					}

					entity->unk20 = kEntityCutBody;
				}
			}

			int length = -1;

			if (camera) {
				length = camera->buildAnimTable(nullptr, nullptr, 0)->frameCount;
			}

			if (engine->verboseParsing) {
				engine->debugLog->logWarning("Cut: %s Lenght: %d", cut->name, length);
			}
		}
	}
}

GameTick::GameTick(ZeroComicoEngine *owner) : engine(owner), ticksPerSecond(0.0f) {
}

void GameTick::cameraCallback(int) {
	ZeroComicoEngine *engine = g_engine;
	Character *mainCharacter = engine->world.mainCharacter;

	if (!mainCharacter->interfaceObject || !mainCharacter->interfaceObject->isOpen) {
		engine->world.updateCamera(mainCharacter, -1);
	}
}

void GameTick::logicTickBeforeAnimation(int) {
	ZeroComicoEngine *engine = g_engine;
	World *world = &engine->world;
	KeyInput *keyInput = engine->keyInput;
	Character *mainCharacter = world->mainCharacter;

	keyInput->readKeys(keyInput->keyState, engine->inputRecordMode);

	if ((keyInput->keyState[keyInput->actions[kKeyActionSkip].scanCode] & kKeyDownMask) != 0 && !keyInput->skipKeyWasDown) {
		engine->skipPressed = 1;
	}

	keyInput->skipKeyWasDown = keyInput->keyState[keyInput->actions[kKeyActionSkip].scanCode] & kKeyDownMask;

	if (world->menuInterface && world->menuInterface->isOpen == 1 && world->menuInterface->menuCode.first) {
		world->menuInterface->menuCode.run();
	}

	for (NamedNode *node = world->characters.first; node; node = node->next) {
		static_cast<Character *>(node)->inMainRoomZone = 0;
	}

	for (NamedNode *portalNode = world->currentRoom->portals.first; portalNode; portalNode = portalNode->next) {
		Portal *portal = static_cast<Portal *>(portalNode);

		for (NamedNode *node = world->characters.first; node; node = node->next) {
			Character *character = static_cast<Character *>(node);

			if (character->room && scumm_stricmp(character->room->name, portal->targetRoomName) == 0 && (character->flags & kCharacterAliveFlag) != 0) {
				character->inMainRoomZone = 1;
			}
		}
	}

	mainCharacter->updateControl(0);

	for (NamedNode *node = world->characters.first; node; node = node->next) {
		Character *character = static_cast<Character *>(node);

		if (character != mainCharacter) {
			character->updateControl(0);
			character->updateEnergy();
		}
	}

	mainCharacter->updateEnergy();
	engine->display->onFrame();

	if (engine->speechTestMode) {
		engine->speech->updateTestMode();
	}

	engine->audioManager->update(0);

	if (engine->consoleEnabled) {
		engine->console.handleKeys();
	}

	if ((!mainCharacter->interfaceObject || !mainCharacter->interfaceObject->isOpen) && (!world->menuInterface || !world->menuInterface->isOpen)) {
		engine->scriptEngine->runNormalThreads();
		engine->scriptEngine->runTriggerThreads();
	}

	if (world->menuInterface && world->menuInterface->closeDelay > 0) {
		--world->menuInterface->closeDelay;
	}

	if (engine->statusMessageFrames <= 0) {
		engine->statusMessageFrames = 0;
	} else {
		--engine->statusMessageFrames;
	}
}

void GameTick::emptyCallback(int) {
}

void GameTick::logicTickAfterAnimation(int) {
	ZeroComicoEngine *engine = g_engine;
	World *world = &engine->world;
	KeyInput *keyInput = engine->keyInput;
	Character *mainCharacter = world->mainCharacter;
	int aggressiveCount = 0;

	if (!engine->busyThisTick && !engine->doorSequenceRunning) {
		engine->lucifer->stepPhysics(world->scene);
	}

	engine->cutRunningPrevTick = engine->cutRunningThisTick;
	engine->cutRunningThisTick = 0;
	engine->busyThisTick = 0;

	for (NamedNode *node = world->characters.first; node; node = node->next) {
		if (node != mainCharacter) {
			static_cast<Character *>(node)->startPushAway();
		}
	}

	mainCharacter->updateControlAfterAnimation();

	for (NamedNode *node = world->characters.first; node; node = node->next) {
		Character *character = static_cast<Character *>(node);

		if (character != mainCharacter) {
			character->updateControlAfterAnimation();
			aggressiveCount += character->aggressive;
		}
	}

	engine->audioManager->setCombatMusic(aggressiveCount != 0);
	engine->saveManager->update();

	for (int i = 0; i < kKeyActionCount; ++i) {
		keyInput->actions[i].wasDown = (uint8)(keyInput->keyState[keyInput->actions[i].scanCode] & kKeyDownMask);
	}
}

void GameTick::frame(World *gameWorld) {
	KeyInput *keyInput = engine->keyInput;
	Lucifer *lucifer = engine->lucifer;
	uint8 *keyState = keyInput->keyState;
	KeyAction *keyActions = keyInput->actions;

	if (keyInput->gamePaused) {
		lucifer->setTimeScale(ticksPerSecond);
		keyInput->readKeys(keyState, engine->inputRecordMode);
	} else {
		Character *player = gameWorld->mainCharacter;

		gameWorld->scene->makeCurrent(0);
		engine->handleCameraKeys(gameWorld);

		if (lucifer->enabled3D) {
			lucifer->beginFrame(0);
		}

		engine->display->resetFrameCounter();
		engine->skipPressed = 0;

		if (player->interfaceObject && player->interfaceObject->isOpen) {
			engine->display->restoreFrame();
		}

		if (lucifer->enabled3D) {
			lucifer->stepSceneTimed(logicTickBeforeAnimation, 0, logicTickAfterAnimation, 0, cameraCallback, 0, emptyCallback, 0);
		} else {
			cameraCallback(0);
			logicTickBeforeAnimation(0);
		}

		if ((!player->interfaceObject || !player->interfaceObject->isOpen) && (!gameWorld->menuInterface || !gameWorld->menuInterface->isOpen) && engine->portalsEnabled) {
			engine->cameraSystem->updateVisibleZones();
		}

		if (gameWorld->shownFixedImage) {
			gameWorld->shownFixedImage->blit(0);
		}

		if (lucifer->enabled3D) {
			Vec3 origin(0.0f, 0.0f, 0.0f);

			lucifer->prepareView(gameWorld->scene);
			gameWorld->updateLightsOnTop(gameWorld->currentRoom, origin, gameWorld->lightsOnTopArg5, gameWorld->lightsOnTopArg6);
			lucifer->drawBackPixmaps(gameWorld->scene);
			lucifer->drawScene(gameWorld->scene);
			lucifer->drawFrontPixmaps(gameWorld->scene);
			lucifer->endScene();
		} else {
			lucifer->drawBackPixmaps(gameWorld->scene);
			lucifer->drawFrontPixmaps(gameWorld->scene);

			if (gameWorld->shownFixedImage) {
				lucifer->endScene();
			}
		}

		if ((keyState[kKeyInfo] & kKeyDownMask) != 0) {
			char imageName[16];

			Common::strlcpy(imageName, "info.bmp", sizeof(imageName));
			engine->imageList.find(imageName);
			GameImage::drawNamedImage(imageName);
		}

		if (gameWorld->menuInterface && gameWorld->menuInterface->unk9C) {
			MenuInterface::bindSnapshotOverlays();
			gameWorld->menuInterface->unk9C = 0;
		}

		if (gameWorld->menuInterface && !gameWorld->menuInterface->disabled && (!player->interfaceObject || !player->interfaceObject->isOpen) && !keyInput->interfaceKeyWasDown) {
			bool menuKeyDown = (keyState[keyActions[kKeyActionInterface].scanCode] & kKeyDownMask) != 0;

			if (menuKeyDown && gameWorld->menuInterface->isOpen == 1 && !engine->busyThisTick && engine->ifEscVariable) {
				engine->writeConfig();
				engine->ifEscVariable->value = 1.0f;
			}

			float menuVariable = 0.0f;

			if (engine->ifMenuIfaceVariable) {
				menuVariable = engine->ifMenuIfaceVariable->value;
			} else {
				warning("GameTick::frame(): the menu interface variable does not exist");
			}

			bool menuOpen = player->state != kStateOperating && !player->currentDialog && !engine->cutRunningPrevTick && engine->portalsEnabled == 1 && !engine->combatMusicActive;
			bool menuRequested = menuKeyDown && !gameWorld->menuInterface->isOpen && !engine->busyThisTick;

			if ((menuVariable != 0.0f || menuOpen) && (menuVariable != 0.0f || menuRequested)) {
				if (gameWorld->menuInterface->menuCode.first) {
					gameWorld->stopAllSay();
					gameWorld->menuInterface->isOpen = 1;
					MenuInterface::bindSnapshotOverlays();
				}

				if (engine->ifEscVariable) {
					engine->ifEscVariable->value = 0.0f;
				}
			}
		}

		keyInput->interfaceKeyWasDown = keyState[keyActions[kKeyActionInterface].scanCode] & kKeyDownMask;
	}

	keyInput->endFrame();

	if ((keyState[kKeyPause] & kKeyDownMask) != 0 && !keyInput->pauseKeyWasDown) {
		if (keyInput->gamePaused == 1) {
			lucifer->setTimeScale(ticksPerSecond);
			keyInput->gamePaused = 0;
		} else {
			keyInput->gamePaused = 1;
		}
	}

	keyInput->pauseKeyWasDown = keyState[kKeyPause] & kKeyDownMask;

	if ((keyState[kKeySnapshot] & kKeyDownMask) != 0 && !keyInput->snapshotKeyWasDown) {
		Common::String path = Common::String::format("%s/Save/Snapshot/Snap", engine->gamePath);

		lucifer->setTimeScale(0.0f);
		lucifer->saveScreenshotNumbered(path.c_str(), -1);
		lucifer->setTimeScale(ticksPerSecond);
	}

	keyInput->snapshotKeyWasDown = keyState[kKeySnapshot] & kKeyDownMask;

	if (!keyInput->gamePaused) {
		gameWorld->runFrameScripts();
		lucifer->endFrame();
	}
}

} // End of namespace ZeroComico

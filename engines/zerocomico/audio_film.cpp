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

#include "audio/mixer.h"
#include "common/archive.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"
#include "graphics/blit.h"
#include "graphics/surface.h"
#include "video/avi_decoder.h"

#include "zerocomico/audio_film.h"
#include "zerocomico/character.h"
#include "zerocomico/cutscene.h"
#include "zerocomico/e3d/api.h"
#include "zerocomico/interface.h"
#include "zerocomico/jfx_stream.h"
#include "zerocomico/sound_driver.h"
#include "zerocomico/text_stream.h"
#include "zerocomico/world.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

namespace {

struct ClassSlotRange {
	int first;
	int count;
};

struct ClassName {
	const char *name;
	int classId;
};

const int kKnownClassCount = 7;
const ClassSlotRange kClassSlotRanges[kKnownClassCount] = {
	{ 0, 1 },
	{ 1, 1 },
	{ 2, 6 },
	{ 8, 6 },
	{ 14, 8 },
	{ 22, 14 },
	{ 36, 2 }
};

const ClassName kClassNames[] = {
	{ "MUSIC", 0 },
	{ "SPEECH", 1 },
	{ "CHARACTER_EVENTS", 2 },
	{ "GAME_EVENTS", 3 },
	{ "FIGHTS", 4 },
	{ "ENVSOUNDS", 5 },
	{ "OBJECT", 6 },
	{ "CUTSCENE", 3 },
	{ nullptr, -1 }
};

const int kPathBufferSize = 2048;
const int kTokenBufferSize = 2048;
const int kCombatCountdown = 560;
const int kKeyDownMask = 0x80;
const int kKeyEscape = 1;
const int kKeyNumPad9 = 73;
const int kKeyNumPad3 = 81;
const int kKeyUp = 200;
const int kKeyLeft = 203;
const int kKeyRight = 205;
const int kKeyDown = 208;
const int kSpeechIndexDigits = 4;
const int kSpeechPrefixLength = 5;
const int kFilmUnitsPerMillisecond = 10000;
const float kCombatMusicVolume = 60.0f;
const float kCombatMusicFloor = 5.0f;
const float kDefaultRampSpeed = 1.4285715f;
const float kMasterVolumeStep = 2.0f;
const float kMasterVolumeMinimum = 2.0f;
const float kMasterVolumeMaximum = 100.0f;
const char kCombatMusicName[] = "combat.mp3";

int parseErrorCode(int32 tokenResult) {
	double converted = (double)(float)tokenResult;
	uint64 bits;

	memcpy(&bits, &converted, sizeof(bits));
	return (int)(uint32)bits;
}

uint32 doubleLowWord(float value) {
	double converted = (double)value;
	uint64 bits;

	memcpy(&bits, &converted, sizeof(bits));
	return (uint32)bits;
}

void getClassSlotRange(int classId, int *first, int *count) {
	*first = 0;
	*count = AudioManager::kSlotCount;

	if (classId >= 0 && classId < kKnownClassCount) {
		*first = kClassSlotRanges[classId].first;
		*count = kClassSlotRanges[classId].count;
	}
}

Graphics::PixelFormat toGraphicsFormat(const E3d::PixelFormat &format) {
	return Graphics::PixelFormat(format.bytesPerPixel, (uint8)format.bitCount[0], (uint8)format.bitCount[1], (uint8)format.bitCount[2], (uint8)format.bitCount[3], (uint8)format.shift[0], (uint8)format.shift[1], (uint8)format.shift[2], (uint8)format.shift[3]);
}

Common::SeekableReadStream *openGameStream(const char *path) {
	return SearchMan.createReadStreamForMember(JfxStream::withoutVirtualRoot(Common::Path(path, '/')));
}

int getBus(const Sound *sound) {
	if (sound->stream) {
		return kSoundBusMusic;
	}

	if (sound->audioClass == AudioManager::kClassSpeech) {
		return kSoundBusSpeech;
	}

	return kSoundBusSfx;
}

float getClassFactor(const Sound *sound, const AudioManager *audio) {
	if (sound->audioClass < 0) {
		return 1.0f;
	}

	if (sound->audioClass >= AudioManager::kClassCount) {
		warning("Sound: audio class %d is out of range", sound->audioClass);

		return 1.0f;
	}

	return (float)((double)audio->classVolume[sound->audioClass] / 100.0);
}

int computeChannelVolume(const Sound *sound, const AudioManager *audio, float volume) {
	return (int)(int64)((double)getClassFactor(sound, audio) * volume * audio->masterVolume * 255.0 / 10000.0);
}

void getListenerPosition(World *world, Vec3 *position, const Vec3 **listener) {
	*listener = position;

	if (world->currentCameraEntity) {
		world->currentCameraEntity->getVector(position, 0);
	} else {
		*listener = nullptr;
	}
}

Sound *createDefaultSound(AudioManager *audio) {
	return new Sound(audio->sampleMinVolume, audio->sampleMaxVolume, audio->sampleNearDistance, audio->sampleFarDistance);
}

}

Sound::Sound() : unk2C(0), channel(-1), audioClass(-1), slot(-1), loop(0), sample(nullptr), stream(nullptr), baseVolume(100.0f), nearDistance(0.0f),
	farDistance(g_engine->metersToUnits(5.0f)), minVolume(0.0f), maxVolume(100.0f), emitter(nullptr) {
}

Sound::Sound(float minimumVolume, float maximumVolume, float nearLimit, float farLimit) : unk2C(0), channel(-1), audioClass(-1), slot(-1), loop(0), sample(nullptr), stream(nullptr),
	baseVolume(100.0f), nearDistance(nearLimit), farDistance(farLimit), minVolume(minimumVolume), maxVolume(maximumVolume), emitter(nullptr) {
}

int Sound::isEmpty() {
	return !sample && !stream;
}

void Sound::updateVolume() {
	AudioManager *audio = g_engine->audioManager;
	if (audio->systemOpen && channel >= 0) {
		if (sample || stream) {
			audio->driver->setVolume(channel, computeChannelVolume(this, audio, baseVolume));
		}
	}
}

void Sound::setVolume(float volume) {
	AudioManager *audio = g_engine->audioManager;
	if (audio->systemOpen && channel >= 0) {
		if (sample || stream) {
			audio->driver->setVolume(channel, computeChannelVolume(this, audio, volume));
		}

		baseVolume = volume;
	}
}

int Sound::load(char *path, int loopFlag, int mode) {
	ZeroComicoEngine *game = g_engine;
	AudioManager *audio = game->audioManager;
	E3d::PathTools *paths = &game->lucifer->api->paths;

	if (!audio->systemOpen) {
		return 1;
	}

	bool isWave = scumm_stricmp(paths->getExtension(path), ".wav") == 0;
	Common::String fullPath;

	if (isWave) {
		fullPath = path;
	} else {
		fullPath = paths->replaceExtension(path, ".mp3");
	}

	setName(paths->getFileName(fullPath.c_str()));
	loop = loopFlag;
	channel = -1;

	if (mode == 1) {
		sample = nullptr;

		if (isWave) {
			warning("Sound::load(): wave files are not supported ('%s')", fullPath.c_str());
		} else {
			Common::SeekableReadStream *file = openGameStream(fullPath.c_str());
			if (file) {
				sample = audio->driver->loadSample(file);
			}
		}

		if (sample) {
			game->debugLog->logError("Sample->Load(%d): %s", audio->loadedSampleCount++, name);

			if (loopFlag) {
				audio->driver->setSampleLoopMode(sample, kSoundLoopNormal);
			} else {
				audio->driver->setSampleLoopMode(sample, kSoundLoopOff);
			}

			stream = nullptr;

			return sample != nullptr;
		}

		game->debugLog->logError("NON TROVO IL SAMPLE %s / %s", fullPath.c_str(), name);

		return 0;
	}

	if (mode == 2) {
		Common::SeekableReadStream *file = openGameStream(fullPath.c_str());

		stream = nullptr;

		if (file) {
			stream = audio->driver->openMusicStream(file, loopFlag != 0);
		}

		sample = nullptr;

		if (stream) {
			game->debugLog->logError("Stream->Load(%d): %s", audio->loadedSampleCount++, name);

			return stream != nullptr;
		}

		game->debugLog->logError("NON TROVO IL SAMPLE %s / %s", fullPath.c_str(), name);

		return 0;
	}

	return 0;
}

int Sound::getLength() {
	AudioManager *audio = g_engine->audioManager;
	if (!audio->systemOpen) {
		return -1;
	}

	if (sample) {
		return (int)audio->driver->getSampleLength(sample);
	}

	if (stream) {
		return (int)audio->driver->getStreamLength(stream);
	}

	return -1;
}

int Sound::getDefaults(int *frequency, int *volume, int *pan, int *priority) {
	AudioManager *audio = g_engine->audioManager;
	if (!audio->systemOpen) {
		return -1;
	}

	if (sample) {
		return audio->driver->getSampleDefaults(sample, frequency, volume, pan, priority) ? 1 : 0;
	}

	return -1;
}

int Sound::getLoop() {
	return loop;
}

int Sound::isPlaying() {
	AudioManager *audio = g_engine->audioManager;
	if (!audio->systemOpen) {
		return 0;
	}

	if (channel >= 0) {
		return audio->driver->isPlaying(channel) ? 1 : 0;
	}

	return 0;
}

void Sound::play(int loopFlag, int slotIndex) {
	AudioManager *audio = g_engine->audioManager;

	if (slotIndex >= AudioManager::kSlotCount) {
		warning("Sound::play(): slot %d is out of range", slotIndex);

		return;
	}

	if (slotIndex >= 0 && audio->systemOpen) {
		loop = loopFlag;

		if (audio->slots[slotIndex]) {
			audio->slots[slotIndex]->stop();
		}

		if (sample) {
			if (loopFlag) {
				audio->driver->setSampleLoopMode(sample, kSoundLoopNormal);
			} else {
				audio->driver->setSampleLoopMode(sample, kSoundLoopOff);
			}

			channel = audio->driver->playSound(sample, getBus(this));
		}

		if (stream) {
			channel = audio->driver->playStream(stream, getBus(this));
		}

		slot = slotIndex;

		if (audio->slots[slotIndex]) {
			audio->slots[slotIndex]->stop();
		}

		audio->slots[slotIndex] = this;
	}
}

void Sound::playPositioned(int loopFlag, int classId, Entity *emitterEntity) {
	ZeroComicoEngine *game = g_engine;
	AudioManager *audio = game->audioManager;

	audioClass = classId;

	if (!audio->systemOpen) {
		return;
	}

	int classSlot = audio->nextClassSlot(classId);
	if (classSlot < 0) {
		warning("Sound::playPositioned(): audio class %d has no slots", classId);

		return;
	}

	if (audio->slots[classSlot]) {
		audio->slots[classSlot]->stop();
	}

	loop = loopFlag;

	if (sample) {
		if (loopFlag) {
			audio->driver->setSampleLoopMode(sample, kSoundLoopNormal);
		} else {
			audio->driver->setSampleLoopMode(sample, kSoundLoopOff);
		}

		channel = audio->driver->playSoundAttrib(sample, -1, 0, -1, getBus(this));

		if (emitterEntity) {
			Vec3 position;
			const Vec3 *listener;

			emitter = emitterEntity;
			getListenerPosition(&game->world, &position, &listener);
			attenuateByDistance(listener, 1);
		} else {
			updateVolume();
		}
	}

	if (stream) {
		channel = audio->driver->playStream(stream, getBus(this));
		updateVolume();
	}

	slot = classSlot;
	audio->slots[classSlot] = this;
}

void Sound::stop() {
	AudioManager *audio = g_engine->audioManager;
	if (audio->systemOpen) {
		loop = 0;

		if (sample && channel >= 0) {
			audio->driver->stopSound(channel);
		}

		if (stream) {
			audio->driver->stopStream(stream);
		}

		if (slot >= 0 && slot < AudioManager::kSlotCount) {
			audio->slots[slot] = nullptr;
		}

		channel = -1;
	}
}

void Sound::unload() {
	ZeroComicoEngine *game = g_engine;
	AudioManager *audio = game->audioManager;
	if (audio->systemOpen) {
		stop();

		if (sample) {
			game->debugLog->logError("Sample->Destroy(%d): %s", audio->loadedSampleCount, name);
			--audio->loadedSampleCount;
			audio->driver->freeSample(sample);
			sample = nullptr;
		}

		if (stream) {
			game->debugLog->logError("Stream->Destroy(%d): %s", audio->loadedSampleCount, name);
			--audio->loadedSampleCount;
			audio->driver->closeStream(stream);
			stream = nullptr;
		}

		channel = -1;
	}
}

void Sound::attenuateByDistance(const Vec3 *listener, int) {
	if (channel >= 0 && emitter && sample) {
		Vec3 position;
		Vec3 difference;

		emitter->getVector(&position, 0);

		if (!listener) {
			warning("Sound::attenuateByDistance(): no listener position");

			return;
		}

		Vec3::subtract(&difference, listener, &position);

		float distance = (float)Vec3::length(&difference);

		distance = (float)((double)distance - (double)nearDistance);

		double range = (double)farDistance - (double)nearDistance;
		double ratio = 0.0;

		if (range == 0.0) {
			warning("Sound::attenuateByDistance(): the near and far distances are equal");
		} else {
			ratio = (double)distance / range;
		}

		float volume = (float)(((double)maxVolume - (double)minVolume) * (1.0 - ratio) + (double)minVolume);

		if (range < (double)distance) {
			volume = minVolume;
		}

		if (distance < 0.0f) {
			volume = maxVolume;
		}

		setVolume(volume);
	}
}

EnvSound::EnvSound(const char *soundName) : sound(nullptr), kind(0), flag2d(0), loop(0), enabled(1), off(0), nearRange(0.0f), farRange(g_engine->metersToUnits(10.0f)),
	minVolume(0.0f), maxVolume(100.0f), unk54(0), timeRangeMin((float)(int)(int64)(1.0 * g_engine->gameTick->ticksPerSecond)),
	timeRangeMax((float)(int)(int64)(10.0 * g_engine->gameTick->ticksPerSecond)), unk60(0), times(0), unk68(0), rampSpeedUp(kDefaultRampSpeed),
	rampSpeedDown(kDefaultRampSpeed), unk74(0), entity(nullptr), pivot(0.0f, 0.0f, 0.0f) {
	setName(soundName);
}

EnvSound::~EnvSound() {
	sound = nullptr;
	entity = nullptr;
}

int EnvSound::resolveSample(char *sampleName) {
	AudioManager *audio = g_engine->audioManager;

	sound = audio->findSample(sampleName, 0);
	if (!sound) {
		sound = audio->loadSample(sampleName, "sound", 0);
	}

	return sound != nullptr;
}

int EnvSound::parse(World *world, TextStream *stream, const char *inlineText) {
	ZeroComicoEngine *game = g_engine;
	TextStream localStream(game->textContext);
	TextStream *source = stream;
	char token[kTokenBufferSize];
	char sampleName[kTokenBufferSize];
	bool finished = false;

	game->progressCounter += 2;

	if (inlineText) {
		localStream.openMemory(inlineText, -1);
		source = &localStream;
	}

	while (!finished && source->getToken(token) >= 0) {
		if (scumm_stricmp(token, "}") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "{") == 0) {
		} else if (scumm_stricmp(token, "Ranges") == 0) {
			source->readFloat(&nearRange, 0);
			source->readFloat(&farRange, 0);
			nearRange = game->metersToUnits(nearRange);
			farRange = game->metersToUnits(farRange);
		} else if (scumm_stricmp(token, "Volumes") == 0) {
			source->readFloat(&minVolume, 0);
			source->readFloat(&maxVolume, 0);
		} else if (scumm_stricmp(token, "Volume") == 0) {
			source->readFloat(&maxVolume, 0);
		} else if (scumm_stricmp(token, "TimeRanges") == 0) {
			source->readFloat(&timeRangeMin, 0);
			source->readFloat(&timeRangeMax, 0);
		} else if (scumm_stricmp(token, "Times") == 0) {
			source->readInt(&times, 0);
		} else if (scumm_stricmp(token, "RampsSpeed") == 0) {
			source->readFloat(&rampSpeedUp, 0);
			source->readFloat(&rampSpeedDown, 0);
		} else if (scumm_stricmp(token, "entity") == 0) {
			int32 result = source->getToken(sampleName);
			if (result < 0) {
				return game->debugLog->logError("Errore nel parsing %d", parseErrorCode(result));
			}

			entity = world->scene->findEntity(sampleName);
			if (!entity) {
				game->debugLog->showMessage("ENVSOUND %s: Non trovo l'entita' %s", name, sampleName);
			}
		} else if (scumm_stricmp(token, "Pivot") == 0) {
			source->readFloat(&pivot.x, 0);
			source->readFloat(&pivot.y, 0);
			source->readFloat(&pivot.z, 0);
		} else if (scumm_stricmp(token, "Loop") == 0) {
			loop = 1;
		} else if (scumm_stricmp(token, "In") == 0 || scumm_stricmp(token, "Run") == 0 || scumm_stricmp(token, "Emitter") == 0) {
			int newKind = kKindEmitter;

			if (scumm_stricmp(token, "In") == 0) {
				newKind = kKindIn;
			} else if (scumm_stricmp(token, "Run") == 0) {
				newKind = kKindRun;
			}

			int32 result = source->getToken(sampleName);
			if (result < 0) {
				return game->debugLog->logError("Errore nel parsing %d", parseErrorCode(result));
			}

			kind = newKind;

			if (!resolveSample(sampleName) && game->audioManager->systemOpen) {
				game->debugLog->showMessage("ENVSOUND %s: Non trovo il sample %s", name, sampleName);
			}
		} else if (scumm_stricmp(token, "3d") == 0) {
			flag2d = 0;
		} else if (scumm_stricmp(token, "2d") == 0) {
			flag2d = 1;
		} else if (scumm_stricmp(token, "off") == 0) {
			off = 1;
			enabled = 0;
		}
	}

	return 1;
}

void EnvSound::rampVolume(Sound *target, float volume) {
	if (target->baseVolume < (double)volume) {
		target->baseVolume = (float)((double)target->baseVolume + (double)rampSpeedUp);
		if (target->baseVolume > (double)volume) {
			target->baseVolume = volume;
		}

		target->setVolume(target->baseVolume);
	}

	if (target->baseVolume > (double)volume) {
		target->baseVolume = (float)((double)target->baseVolume - (double)rampSpeedDown);
		if (target->baseVolume < (double)volume) {
			target->baseVolume = volume;
		}

		target->setVolume(target->baseVolume);
	}
}

void EnvSound::setEnabled(int enable) {
	if (enable) {
		update(nullptr, 1);
	} else if (sound) {
		sound->setVolume(0.0f);
		sound->stop();
	}

	enabled = enable;
}

void EnvSound::update(const Vec3 *listener, int start) {
	if (!sound || !enabled) {
		return;
	}

	if (kind == kKindIn) {
		if (start) {
			sound->playPositioned(loop, AudioManager::kClassEnvSounds, nullptr);
			sound->setVolume(minVolume);
		}

		rampVolume(sound, maxVolume);
	} else if (kind == kKindEmitter) {
		if (start) {
			sound->playPositioned(loop, AudioManager::kClassEnvSounds, nullptr);
			sound->setVolume(0.0f);
		}

		if (entity && listener) {
			Vec3 position;
			Vec3 difference;

			entity->getVector(&position, 0);

			if (flag2d == 1) {
				position.y = listener->y;
			}

			Vec3::subtract(&difference, listener, &position);

			float distance = (float)Vec3::length(&difference);

			distance = (float)((double)distance - (double)nearRange);

			double range = (double)farRange - (double)nearRange;
			double ratio = 0.0;

			if (range == 0.0) {
				warning("EnvSound::update(): the near and far ranges of '%s' are equal", name);
			} else {
				ratio = (double)distance / range;
			}

			float volume = (float)(((double)maxVolume - (double)minVolume) * (1.0 - ratio) + (double)minVolume);

			if (range < (double)distance) {
				volume = minVolume;
			}

			if (distance < 0.0f) {
				volume = maxVolume;
			}

			sound->setVolume(volume);
		}
	}
}

EnvSoundSet::EnvSoundSet() : room(nullptr), startPending(0), musicVolume(100.0f), chSoundCount(0) {
	memset(musicPath, 0, sizeof(musicPath));
	memset(chSounds, 0, sizeof(chSounds));
}

void EnvSoundSet::clear() {
	EnvSound *next;

	for (EnvSound *current = static_cast<EnvSound *>(envSounds.first); current; current = next) {
		next = static_cast<EnvSound *>(current->next);
		delete current;
	}

	envSounds.clear();
	memset(musicPath, 0, sizeof(musicPath));
	memset(chSounds, 0, sizeof(chSounds));
	startPending = 0;
	chSoundCount = 0;
}

void EnvSoundSet::update(World *world) {
	int start = startPending;
	Vec3 position;
	const Vec3 *listener;

	getListenerPosition(world, &position, &listener);

	for (EnvSound *current = static_cast<EnvSound *>(envSounds.first); current; current = static_cast<EnvSound *>(current->next)) {
		current->update(listener, start);
	}

	startPending = 0;
}

EnvSound *EnvSoundSet::findEnvSound(const char *soundName) {
	return static_cast<EnvSound *>(envSounds.find(soundName));
}

int EnvSoundSet::parseKeyword(Room *owner, World *world, TextStream *stream, const char *keyword) {
	ZeroComicoEngine *game = g_engine;
	AudioManager *audio = game->audioManager;
	char token[kTokenBufferSize];

	room = owner;

	if (scumm_stricmp(keyword, "music:") == 0) {
		stream->getToken(token);

		if (game->allInRoot) {
			Common::strlcpy(musicPath, token, sizeof(musicPath));
		} else {
			snprintf(musicPath, sizeof(musicPath), "%s/music/%s", game->gamePath, token);
		}

		if (!stream->readFloat(&musicVolume, 1)) {
			musicVolume = audio->classVolumeDefault[0];
		}
	} else if (scumm_stricmp(keyword, "chsound") == 0) {
		if (chSoundCount >= kMaxChSounds) {
			warning("EnvSoundSet::parseKeyword(): more than %d character sounds", (int)kMaxChSounds);

			return 0;
		}

		ChSoundEntry *entry = &chSounds[chSoundCount];

		stream->getToken(token);
		Common::strlcpy(entry->name, token, sizeof(entry->name));
		stream->readInt(&entry->index, 0);
		stream->getToken(token);

		Sound *found = audio->findSample(token, 0);
		if (!found) {
			found = audio->loadSample(token, "sound/steps", 0);
		}

		if (!found && audio->systemOpen) {
			game->debugLog->showMessage("chsound %s: Non trovo il sample %s", entry->name, token);
		}

		entry->sample = found;
		++chSoundCount;
	} else if (scumm_stricmp(keyword, "envsound") == 0) {
		stream->getToken(token);

		EnvSound *envSound = findEnvSound(token);
		bool created = false;

		if (!envSound) {
			envSound = new EnvSound(token);
			created = true;
		}

		if (!envSound->parse(world, stream, nullptr)) {
			if (created) {
				delete envSound;
			} else {
				warning("EnvSoundSet::parseKeyword(): the environment sound '%s' was defined twice and the second definition is not valid", envSound->name);
			}

			return 0;
		}

		if (!created) {
			warning("EnvSoundSet::parseKeyword(): the environment sound '%s' is defined twice", envSound->name);
		} else if (envSound->sound) {
			envSounds.append(envSound, nullptr);
		} else {
			delete envSound;
		}
	}

	return 1;
}

int EnvSoundSet::activate() {
	ZeroComicoEngine *game = g_engine;
	AudioManager *audio = game->audioManager;

	audio->setMusic(musicPath, musicVolume, 0);

	if (audio->currentEnvSoundSet != this) {
		audio->stopClassSounds(AudioManager::kClassEnvSounds);
		startPending = 1;

		for (int i = 0; i < chSoundCount; ++i) {
			ChSoundEntry *entry = &chSounds[i];
			if (!entry->character) {
				entry->character = static_cast<Character *>(game->world.characters.find(entry->name));
			}

			if (entry->character) {
				if (entry->index < 0 || entry->index >= 16) {
					warning("EnvSoundSet::activate(): character sound index %d is out of range", entry->index);
				} else {
					entry->character->samples[entry->index] = entry->sample;
				}
			}
		}
	}

	audio->currentEnvSoundSet = this;
	return 1;
}

AudioManager::AudioManager() : musicChangePending(0), sampleNearDistance(0.0f), sampleFarDistance(0.0f), sampleMinVolume(0.0f), sampleMaxVolume(0.0f), unkC14(0), unkC18(0),
	volumeDirtyToken(0.0f), masterVolume(0.0f), musicRampStep(0.0f), musicTargetVolume(0.0f), combatSavedVolume(0.0f), engine(nullptr), driver(nullptr), systemOpen(0),
	loadedSampleCount(0), combatCounter(0), currentEnvSoundSet(nullptr), pushedMusicVolume(0.0f), pushedMasterVolume(0.0f), pushedMusicSet(nullptr), combatFadeStep(0.0f),
	filmCallbackToggle(0) {
	nextMusicPath[0] = 0;
	currentMusicPath[0] = 0;
	lastMusicPath[0] = 0;
	pushedMusicPath[0] = 0;
	combatRestoreMusic[0] = 0;
	memset(classSlotCounter, 0, sizeof(classSlotCounter));
	memset(requestedVolume, 0, sizeof(requestedVolume));
	memset(classVolume, 0, sizeof(classVolume));
	memset(classVolumeStack, 0, sizeof(classVolumeStack));
	memset(classVolumeDefault, 0, sizeof(classVolumeDefault));
	memset(slots, 0, sizeof(slots));
	reset();
}

int AudioManager::getDriverCount() {
	return 1;
}

const char *AudioManager::getDriverName(int) {
	return "Default output";
}

void AudioManager::closeSystem() {
	if (systemOpen) {
		driver->stopAllChannels();
		driver->close();
	}
}

int AudioManager::initSystem(int deviceIndex, int mode, void *) {
	ZeroComicoEngine *game = g_engine;
	int rate = 44100;

	game->debugLog->logError("AUDIO SYSTEM: %d,%d,%d, res: %d", deviceIndex, mode, (int)kSlotCount, 1);

	if (mode == 1 || mode == 2) {
		rate = 22050;
	}

	game->debugLog->logError("AUDIO SYSTEM: freq: %d, mix_res: %d", rate, 1);
	systemOpen = 1;

	if (!driver->init(g_system->getMixer(), kMaxChannels, mode)) {
		systemOpen = 0;
	}

	return systemOpen;
}

Sound *AudioManager::findSample(const char *name, int second) {
	E3d::PathTools *paths = &g_engine->lucifer->api->paths;
	const char *path = name;
	if (scumm_stricmp(paths->getExtension(path), ".wav") != 0) {
		path = paths->replaceExtension(path, ".mp3");
	}

	const char *baseName = paths->getFileName(path);

	if (second) {
		return static_cast<Sound *>(samplesSecond.find(baseName));
	}

	return static_cast<Sound *>(samples.find(baseName));
}

int AudioManager::unloadSample(const char *name, int second) {
	if (!systemOpen) {
		return 1;
	}

	Sound *found = findSample(name, second);
	if (!found) {
		return 0;
	}

	found->stop();
	found->unload();

	if (second) {
		samplesSecond.remove(found);
	} else {
		samples.remove(found);
	}

	delete found;
	return 1;
}

Sound *AudioManager::loadSample(const char *name, const char *directory, int second) {
	ZeroComicoEngine *game = g_engine;

	if (!systemOpen) {
		return nullptr;
	}

	Sound *found = findSample(name, second);
	if (!found) {
		char buffer[kPathBufferSize];

		found = createDefaultSound(this);
		snprintf(buffer, sizeof(buffer), "%s/%s/%s", game->gamePath, directory, name);

		if (!found->load(buffer, 0, 1)) {
			game->debugLog->logError("error reading sample %s", name);
			delete found;

			return nullptr;
		}

		if (second) {
			samplesSecond.append(found, nullptr);
		} else {
			samples.append(found, nullptr);
		}
	}

	return found;
}

void AudioManager::refreshClassVolumes(int slotIndex) {
	int first = slotIndex;
	int end = slotIndex + 1;

	if (slotIndex == -1) {
		first = 0;
		end = kSlotCount;
	}

	if (first < 0 || end > kSlotCount) {
		warning("AudioManager::refreshClassVolumes(): slot %d is out of range", slotIndex);

		return;
	}

	for (int i = first; i < end; ++i) {
		if (slots[i]) {
			slots[i]->updateVolume();
		}
	}
}

int AudioManager::saveState(Common::WriteStream *stream) {
	ZeroComicoEngine *game = g_engine;
	E3d::PathTools *paths = &game->lucifer->api->paths;
	char buffer[kPathBufferSize];

	for (NamedNode *roomNode = game->world.rooms.first; roomNode; roomNode = roomNode->next) {
		Room *room = static_cast<Room *>(roomNode);
		for (NamedNode *soundNode = room->soundSet.envSounds.first; soundNode; soundNode = soundNode->next) {
			if (!static_cast<EnvSound *>(soundNode)->enabled) {
				stream->writeString(Common::String::format("esnd_off: %s %s\n", room->name, soundNode->name));
			}
		}
	}

	const char *setName = "none";

	if (currentEnvSoundSet && currentEnvSoundSet->room) {
		setName = currentEnvSoundSet->room->name;
	}

	stream->writeString(Common::String::format("cur_esndset: %s\n", setName));

	const char *musicName = currentMusicPath;
	float volume = musicTargetVolume;

	snprintf(buffer, sizeof(buffer), "%s/music/%s", game->gamePath, kCombatMusicName);

	if (scumm_stricmp(currentMusicPath, buffer) != 0) {
		musicName = lastMusicPath;
		volume = combatSavedVolume;
	}

	stream->writeString(Common::String::format("cur_music: \"%s\" %d\n", paths->getFileName(musicName), (int)doubleLowWord(volume)));
	stream->writeString("music_end.\n");
	return 1;
}

int AudioManager::loadState(TextStream *stream) {
	ZeroComicoEngine *game = g_engine;
	World *world = &game->world;
	char token[kTokenBufferSize];
	char setName[kTokenBufferSize];
	char musicName[kTokenBufferSize];
	char roomName[kTokenBufferSize];
	char soundName[kTokenBufferSize];
	float volume = kCombatMusicVolume;
	bool finished = false;

	setName[0] = 0;
	musicName[0] = 0;

	for (NamedNode *roomNode = world->rooms.first; roomNode; roomNode = roomNode->next) {
		for (NamedNode *soundNode = static_cast<Room *>(roomNode)->soundSet.envSounds.first; soundNode; soundNode = soundNode->next) {
			static_cast<EnvSound *>(soundNode)->enabled = 1;
		}
	}

	while (!finished && stream->getToken(token) >= 0) {
		if (scumm_stricmp(token, "esnd_off:") == 0) {
			int32 result = stream->getToken(roomName);
			if (result < 0) {
				return game->debugLog->logError("Errore nel parsing %d", parseErrorCode(result));
			}

			result = stream->getToken(soundName);
			if (result < 0) {
				return game->debugLog->logError("Errore nel parsing %d", parseErrorCode(result));
			}

			Room *room = static_cast<Room *>(world->rooms.find(roomName));
			if (room) {
				EnvSound *envSound = room->soundSet.findEnvSound(soundName);
				if (envSound) {
					envSound->enabled = 0;
				}
			}
		} else if (scumm_stricmp(token, "cur_esndset:") == 0) {
			int32 result = stream->getToken(setName);
			if (result < 0) {
				return game->debugLog->logError("Errore nel parsing %d", parseErrorCode(result));
			}
		} else if (scumm_stricmp(token, "cur_music:") == 0) {
			int32 result = stream->getToken(musicName);
			if (result < 0) {
				return game->debugLog->logError("Errore nel parsing %d", parseErrorCode(result));
			}

			stream->readFloat(&volume, 0);
		} else {
			finished = scumm_stricmp(token, "music_end.") == 0;
		}
	}

	Room *current = static_cast<Room *>(world->rooms.find(setName));
	if (current) {
		currentEnvSoundSet = nullptr;
		current->soundSet.activate();
		currentEnvSoundSet = nullptr;

		return current->soundSet.activate();
	}

	return 0;
}

void AudioManager::pushClassVolume(int classId, float volume) {
	if (classId < 0 || classId >= kClassCount) {
		warning("AudioManager::pushClassVolume(): audio class %d is out of range", classId);

		return;
	}

	classVolumeStack[classId] = classVolume[classId];
	classVolume[classId] = volume;
	volumeDirtyToken = -1.0f;

	for (int i = 0; i < kSlotCount; ++i) {
		if (slots[i]) {
			slots[i]->updateVolume();
		}
	}
}

void AudioManager::popClassVolume(int classId) {
	if (classId < 0 || classId >= kClassCount) {
		warning("AudioManager::popClassVolume(): audio class %d is out of range", classId);

		return;
	}

	classVolume[classId] = classVolumeStack[classId];
	volumeDirtyToken = -1.0f;
}

int AudioManager::destroyMusic() {
	if (!music.isEmpty()) {
		music.unload();
	}

	reset();
	return 1;
}

void AudioManager::reset() {
	ZeroComicoEngine *game = g_engine;
	Sound *next;

	game->debugLog->logError("AUDIO REF COUNTER PRIMA DELLA DISTRUZIONE: %d", loadedSampleCount);

	for (Sound *current = static_cast<Sound *>(samples.first); current; current = next) {
		next = static_cast<Sound *>(current->next);
		current->unload();
		delete current;
	}

	samples.clear();

	for (Sound *current = static_cast<Sound *>(samplesSecond.first); current; current = next) {
		next = static_cast<Sound *>(current->next);
		current->unload();
		delete current;
	}

	samplesSecond.clear();
	game->debugLog->logError("AUDIO REF COUNTER DOPO  DELLA DISTRUZIONE: %d", loadedSampleCount);
	memset(classVolume, 0, sizeof(classVolume));
	memset(classVolumeStack, 0, sizeof(classVolumeStack));

	for (int i = 0; i < kClassCount; ++i) {
		classVolumeDefault[i] = 100.0f;
		requestedVolume[i] = 100.0f;
		classVolume[i] = 100.0f;
	}

	requestedVolume[0] = 100.0f;
	memset(classSlotCounter, 0, sizeof(classSlotCounter));
	memset(slots, 0, sizeof(slots));
	musicTargetVolume = 0.0f;
	volumeDirtyToken = -100.0f;
	musicChangePending = 0;
	nextMusicPath[0] = 0;
	currentMusicPath[0] = 0;
	masterVolume = 100.0f;
	musicRampStep = 4.0f;
	unkC14 = 0;
	unkC18 = 0;
	lastMusicPath[0] = 0;
	combatSavedVolume = kCombatMusicVolume;
	combatCounter = 0;
	combatFadeStep = 2.0f;
	game->combatMusicActive = 0;
	sampleMinVolume = 0.0f;
	sampleMaxVolume = 100.0f;
	sampleNearDistance = 0.0f;
	sampleFarDistance = game->metersToUnits(10.0f);
}

void AudioManager::setMusic(const char *path, float volume, int immediate) {
	ZeroComicoEngine *game = g_engine;
	char buffer[kPathBufferSize];

	if (!systemOpen) {
		return;
	}

	if (immediate) {
		if (!path) {
			warning("AudioManager::setMusic(): no music path for an immediate change");

			return;
		}

		Common::strlcpy(nextMusicPath, path, sizeof(nextMusicPath));
		music.baseVolume = 0.0f;
		musicChangePending = 1;
		update(1);
		musicChangePending = 0;
		musicTargetVolume = volume;
		requestedVolume[0] = volume;
		music.setVolume(volume);

		return;
	}

	snprintf(buffer, sizeof(buffer), "%s/music/%s", game->gamePath, kCombatMusicName);

	if (scumm_stricmp(currentMusicPath, buffer) != 0) {
		if (!path) {
			warning("AudioManager::setMusic(): no music path");
		} else if (*path) {
			Common::strlcpy(lastMusicPath, path, sizeof(lastMusicPath));
		}
	} else {
		path = lastMusicPath;
		volume = combatSavedVolume;
		musicChangePending = 0;
	}

	requestedVolume[0] = volume;

	if (!musicChangePending && (!path || *path)) {
		if (path && scumm_stricmp(path, currentMusicPath) != 0) {
			Common::strlcpy(nextMusicPath, path, sizeof(nextMusicPath));
			musicChangePending = 1;
		} else {
			musicTargetVolume = volume;
		}
	}
}

int AudioManager::nextClassSlot(int classId) {
	int first;
	int count;
	int attempts = 0;
	int index = 0;

	if (classId < 0) {
		return -1;
	}

	if (classId >= kClassCount) {
		warning("AudioManager::nextClassSlot(): audio class %d is out of range", classId);

		return -1;
	}

	getClassSlotRange(classId, &first, &count);

	while (true) {
		index = classSlotCounter[classId];
		classSlotCounter[classId] = index + 1;
		if (classSlotCounter[classId] >= count) {
			classSlotCounter[classId] = 0;
		}

		++attempts;

		Sound *candidate = slots[index + first];
		if (!candidate) {
			break;
		}

		if ((!candidate->getLoop() && !candidate->isPlaying()) || attempts > count) {
			candidate->stop();

			return index + first;
		}
	}

	return index + first;
}

void AudioManager::stopClassSounds(int classId) {
	int first;
	int count;

	if (!systemOpen) {
		return;
	}

	getClassSlotRange(classId, &first, &count);

	for (int i = first; i < first + count; ++i) {
		if (slots[i]) {
			slots[i]->stop();
			slots[i] = nullptr;
		}
	}
}

void AudioManager::update(int immediate) {
	ZeroComicoEngine *game = g_engine;
	uint8 *keys = game->keyInput->keyState;

	if (!systemOpen) {
		return;
	}

	if (!immediate && currentEnvSoundSet) {
		currentEnvSoundSet->update(&game->world);
	}

	if ((keys[kKeyNumPad3] & kKeyDownMask) != 0) {
		masterVolume = (float)((double)masterVolume - kMasterVolumeStep);
		if (masterVolume < kMasterVolumeMinimum) {
			masterVolume = kMasterVolumeMinimum;
		}
	}

	if ((keys[kKeyNumPad9] & kKeyDownMask) != 0) {
		masterVolume = (float)((double)masterVolume + kMasterVolumeStep);
		if (masterVolume > kMasterVolumeMaximum) {
			masterVolume = kMasterVolumeMaximum;
		}
	}

	if (musicChangePending) {
		if (!music.isEmpty()) {
			musicTargetVolume = 0.0f;
		}

		if (music.baseVolume == 0.0f || music.isEmpty()) {
			music.updateVolume();
			music.unload();
			music.setVolume(0.0f);
			music.load(nextMusicPath, 1, 2);
			music.playPositioned(1, kClassMusic, nullptr);
			Common::strlcpy(currentMusicPath, nextMusicPath, sizeof(currentMusicPath));
			nextMusicPath[0] = 0;
			musicChangePending = 0;
			musicTargetVolume = requestedVolume[0];
		}
	}

	if (!immediate) {
		if (!music.isEmpty() && music.baseVolume < (double)musicTargetVolume) {
			music.baseVolume = (float)((double)music.baseVolume + (double)musicRampStep);
			if (music.baseVolume > (double)musicTargetVolume) {
				music.baseVolume = musicTargetVolume;
			}

			music.setVolume(music.baseVolume);
		}

		if (!music.isEmpty() && music.baseVolume > (double)musicTargetVolume) {
			music.baseVolume = (float)((double)music.baseVolume - (double)musicRampStep);
			if (music.baseVolume < 0.0f) {
				music.baseVolume = 0.0f;
			}

			music.setVolume(music.baseVolume);
		}
	}

	if (volumeDirtyToken != masterVolume) {
		for (int i = 0; i < kSlotCount; ++i) {
			if (slots[i]) {
				slots[i]->updateVolume();
			}
		}

		volumeDirtyToken = masterVolume;
	}

	updatePositional(&game->world);
}

void AudioManager::updatePositional(World *world) {
	Vec3 position;
	const Vec3 *listener;

	getListenerPosition(world, &position, &listener);

	if (slots[2]) {
		slots[2]->attenuateByDistance(listener, 1);
	}
}

int AudioManager::parseKeyword(TextStream *stream, const char *keyword) {
	char token[kTokenBufferSize];

	if (scumm_stricmp(keyword, "SetDefaultVolume") == 0) {
		stream->getToken(token);

		int classId = findClassId(token);
		if (classId >= 0) {
			stream->readFloat(&classVolumeDefault[classId], 0);
		}
	}

	return 1;
}

int AudioManager::findClassId(const char *className) {
	for (int i = 0; kClassNames[i].name; ++i) {
		if (scumm_stricmp(kClassNames[i].name, className) == 0) {
			return kClassNames[i].classId;
		}
	}

	return -1;
}

void AudioManager::setCombatMusic(int enable) {
	ZeroComicoEngine *game = g_engine;
	char buffer[kPathBufferSize];

	if (game->combatMusicDisabled) {
		return;
	}

	if (game->doorSequenceRunning) {
		enable = 0;
	}

	if (game->combatMusicActive == enable) {
		return;
	}

	if (enable) {
		snprintf(buffer, sizeof(buffer), "%s/music/%s", game->gamePath, kCombatMusicName);

		if (scumm_stricmp(currentMusicPath, buffer) != 0) {
			Common::strlcpy(combatRestoreMusic, currentMusicPath, sizeof(combatRestoreMusic));
			combatSavedVolume = musicTargetVolume;
		}

		setMusic(buffer, kCombatMusicVolume, 1);
		game->combatMusicActive = enable;
		combatCounter = kCombatCountdown;
		combatFadeStep = (float)((double)musicTargetVolume / (double)kCombatCountdown);
	} else if (combatCounter < 0 || game->doorSequenceRunning) {
		setMusic(combatRestoreMusic, combatSavedVolume, 0);
		game->combatMusicActive = 0;
	} else {
		--combatCounter;
		musicTargetVolume = (float)((double)musicTargetVolume - (double)combatFadeStep);
		if (musicTargetVolume < kCombatMusicFloor) {
			musicTargetVolume = kCombatMusicFloor;
		}
	}
}

SpeechSpeaker::SpeechSpeaker() : entryCount(0), entries(new SpeechEntry[kMaxEntries]) {
	name[0] = 0;
	memset(entries, 0, kMaxEntries * sizeof(SpeechEntry));
}

SpeechSpeaker::~SpeechSpeaker() {
	for (int i = 0; i < entryCount; ++i) {
		delete[] entries[i].text;
		delete entries[i].sample;
	}

	delete[] entries;
	entries = nullptr;
}

void SpeechSpeaker::clear() {
	for (int i = 0; i < entryCount; ++i) {
		delete[] entries[i].text;

		if (entries[i].sample) {
			entries[i].sample->unload();
			delete entries[i].sample;
		}

		entries[i].text = nullptr;
		entries[i].sample = nullptr;
	}

	name[0] = 0;
	entryCount = 0;
}

void SpeechSpeaker::unloadSample(int index) {
	if (index < 0 || index >= kMaxEntries) {
		warning("SpeechSpeaker::unloadSample(): line %d is out of range", index);

		return;
	}

	Sound *found = entries[index].sample;
	if (found) {
		found->unload();
		delete found;
		entries[index].sample = nullptr;
	}
}

Sound *SpeechSpeaker::loadSample(int index) {
	ZeroComicoEngine *game = g_engine;
	Sound *created = createDefaultSound(game->audioManager);
	char buffer[kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "%s/speech/%s/%s%04d.mp3", game->gamePath, game->mainplaceName, name, index);

	if (created->load(buffer, 0, 1)) {
		return created;
	}

	game->debugLog->logError("error reading speech sample: %s", buffer);
	delete created;
	return nullptr;
}

Speech::Speech(ZeroComicoEngine *owner) : engine(owner), testSpeaker(0), testLine(0), testModeEnabled(1) {
	traceBuffer[0] = 0;
	filePath[0] = 0;
	memset(testPreviousKey, 0, sizeof(testPreviousKey));
}

void Speech::freeEntryList(SpeechEntry *entry) {
	if (!entry) {
		warning("Speech::freeEntryList(): no entry");

		return;
	}

	if (!entry->keep && entry->sample) {
		entry->sample->unload();
		delete entry->sample;
		entry->sample = nullptr;
	}
}

void Speech::updateTestMode() {
	uint8 *keys = engine->keyInput->keyState;
	bool changed = false;

	if (!testPreviousKey[0]) {
		changed = (keys[kKeyRight] & kKeyDownMask) != 0;
	}

	testPreviousKey[0] = keys[kKeyRight] & kKeyDownMask;

	if (!testPreviousKey[1] && (keys[kKeyLeft] & kKeyDownMask) != 0) {
		testLine -= 2;
		if (testLine < 0) {
			testLine = 0;
		}

		changed = true;
	}

	testPreviousKey[1] = keys[kKeyLeft] & kKeyDownMask;

	if (!testPreviousKey[2] && (keys[kKeyUp] & kKeyDownMask) != 0) {
		changed = true;
		testLine = 0;
		++testSpeaker;

		if (testSpeaker >= kMaxSpeakers || !speakers[testSpeaker].name[0]) {
			--testSpeaker;
		}
	}

	testPreviousKey[2] = keys[kKeyUp] & kKeyDownMask;

	if (!testPreviousKey[3] && (keys[kKeyDown] & kKeyDownMask) != 0) {
		changed = true;
		testLine = 0;
		--testSpeaker;

		if (testSpeaker < 0 || !speakers[testSpeaker].name[0]) {
			++testSpeaker;
		}
	}

	testPreviousKey[3] = keys[kKeyDown] & kKeyDownMask;

	if (!changed || !testModeEnabled) {
		return;
	}

	SpeechSpeaker *speaker = &speakers[testSpeaker];

	if (testLine) {
		const char *previousText = speaker->entries[testLine - 1].text;
		if (previousText) {
			char digits[kSpeechIndexDigits + 1];

			memcpy(digits, previousText + 1, kSpeechIndexDigits);
			digits[kSpeechIndexDigits] = 0;
			speaker->unloadSample(atoi(digits));
		}
	}

	bool proceed = testLine < speaker->entryCount;
	if (!proceed) {
		testLine = 0;
		++testSpeaker;
		proceed = testSpeaker < kMaxSpeakers && speakers[testSpeaker].name[0];
	}

	if (proceed) {
		speaker = &speakers[testSpeaker];

		Character *character = static_cast<Character *>(engine->world.characters.find(speaker->name));
		if (!character) {
			warning("Speech::updateTestMode(): no character named '%s'", speaker->name);

			return;
		}

		char *text = speaker->entries[testLine].text;
		if (!text) {
			warning("Speech::updateTestMode(): line %d of '%s' has no text", testLine, speaker->name);

			return;
		}

		character->stopSay();
		character->say(text, 0, 0, 0);
		Layer::printfColored(engine->characterCombat->sayOverlay, 5.0f, 60.0f, (int)character->speechColor, "%s: \"%s\"", character->name, text);
		++testLine;
	} else {
		testModeEnabled = 0;
	}
}

int Speech::resetSpeakers() {
	for (int i = 0; i < kMaxSpeakers && speakers[i].name[0]; ++i) {
		speakers[i].clear();
	}

	if (engine->speechTracing) {
		snprintf(filePath, sizeof(filePath), "%s/%s/gameplay/%s%s", engine->gamePath, engine->mainplaceName, "speech", engine->scriptExtension);
		trace("//SpeechTracer File Map!MainPlace: %s ... %s // %s \n//------------------------\n\n", engine->mainplaceName, "Sep 28 2001", "11:20:54");
	}

	return 1;
}

void Speech::clearSpeakers() {
	for (int i = 0; i < kMaxSpeakers && speakers[i].name[0]; ++i) {
		speakers[i].clear();
	}
}

int Speech::trace(const char *format, ...) {
	va_list arguments;

	va_start(arguments, format);

	if (engine->speechTracing) {
		vsnprintf(traceBuffer, sizeof(traceBuffer), format, arguments);
	}

	va_end(arguments);
	return 1;
}

int Speech::findTextIndex(SpeechSpeaker *speaker, const char *text) {
	int skip = 0;

	if (!engine->speechTracing) {
		skip = kSpeechPrefixLength;
	}

	for (int i = 0; i < speaker->entryCount; ++i) {
		const char *entryText = speaker->entries[i].text;
		if (entryText && scumm_stricmp(entryText + skip, text) == 0) {
			return i;
		}
	}

	return -1;
}

int Speech::registerText(const char *speakerName, char *text) {
	if (!text || !*text || !TextStream::firstToken(engine->textContext, text)) {
		return 0;
	}

	SpeechSpeaker *speaker = findSpeaker(speakerName);
	if (!speaker) {
		return 0;
	}

	int index = findTextIndex(speaker, text);
	if (index >= 0) {
		if (!engine->speechTracing) {
			snprintf(traceBuffer, sizeof(traceBuffer), "_%04d%s", index, text);
			memcpy(text, traceBuffer, strlen(traceBuffer) + 1);
		}
	} else {
		index = speaker->entryCount;
		if (index >= SpeechSpeaker::kMaxEntries) {
			warning("Speech::registerText(): the speaker '%s' has more than %d lines", speaker->name, (int)SpeechSpeaker::kMaxEntries);

			return 0;
		}

		if (!engine->speechTracing) {
			snprintf(traceBuffer, sizeof(traceBuffer), "_%04d%s", index, text);
			memcpy(text, traceBuffer, strlen(traceBuffer) + 1);
		}

		uint32 length = strlen(text);
		char *copy = new char[length + 1];

		memcpy(copy, text, length + 1);
		speaker->entries[index].text = copy;
		speaker->entries[index].sample = nullptr;

		if (engine->speechTracing) {
			Sound *probe = createDefaultSound(engine->audioManager);
			char path[kPathBufferSize];

			snprintf(path, sizeof(path), "%s/speech/%s/%s%04d.mp3", engine->gamePath, engine->mainplaceName, speaker->name, speaker->entryCount);

			if (probe->load(path, 0, 1)) {
				probe->unload();
			}

			delete probe;
			snprintf(traceBuffer, sizeof(traceBuffer), "%s: \"%s\"\n", speaker->name, text);
			engine->debugLog->appendToFile(filePath, traceBuffer);
		}

		++speaker->entryCount;
	}

	return 1;
}

SpeechSpeaker *Speech::findSpeaker(const char *speakerName) {
	int i = 0;
	while (i < kMaxSpeakers && speakers[i].name[0]) {
		if (scumm_stricmp(speakerName, speakers[i].name) == 0) {
			return &speakers[i];
		}

		++i;
	}

	if (i >= kMaxSpeakers) {
		warning("Speech::findSpeaker(): no free slot for the speaker '%s'", speakerName);

		return nullptr;
	}

	if (strlen(speakerName) >= sizeof(speakers[i].name)) {
		warning("Speech::findSpeaker(): the speaker name '%s' is longer than %d characters", speakerName, (int)sizeof(speakers[i].name) - 1);
	}

	Common::strlcpy(speakers[i].name, speakerName, sizeof(speakers[i].name));
	speakers[i].entryCount = 0;
	return &speakers[i];
}

Sound *Speech::getTextSample(const char *speakerName, const uint8 *text, SpeechEntry **entries, int keep) {
	if (*text != '_') {
		return nullptr;
	}

	SpeechSpeaker *speaker = findSpeaker(speakerName);
	if (!speaker) {
		return nullptr;
	}

	char digits[kSpeechIndexDigits + 1];
	int length = 0;
	while (length < kSpeechIndexDigits && text[1 + length]) {
		digits[length] = (char)text[1 + length];
		++length;
	}

	digits[length] = 0;

	int index = atoi(digits);
	if (index < 0 || index >= SpeechSpeaker::kMaxEntries) {
		warning("Speech::getTextSample(): line %d of '%s' is out of range", index, speakerName);

		return nullptr;
	}

	SpeechEntry *entry = &speaker->entries[index];
	Sound *found = entry->sample;
	if (!found) {
		found = speaker->loadSample(index);
	}

	entry->sample = found;
	entry->keep = keep;

	if (entries) {
		*entries = entry;
	}

	return found;
}

uint8 *Speech::playTextSample(const char *speakerName, uint8 *text, SpeechEntry **entries, int play) {
	if (*text != '_') {
		return text;
	}

	if (play) {
		if (!entries) {
			warning("Speech::playTextSample(): no entry slot");

			return text;
		}

		if (!*entries) {
			getTextSample(speakerName, text, entries, 0);
		}

		if (!*entries) {
			return text;
		}

		if (!engine->audioManager->systemOpen) {
			(*entries)->sample = nullptr;
		}

		if ((*entries)->sample) {
			(*entries)->sample->playPositioned(0, AudioManager::kClassSpeech, nullptr);
		}
	}

	if (engine->speechEnumeration) {
		return text;
	}

	return text + kSpeechPrefixLength;
}

Film::Film() : decoder(nullptr), frameImage(nullptr), escapeWasDown(0) {
}

Film::~Film() {
	delete decoder;
	decoder = nullptr;
	delete frameImage;
	frameImage = nullptr;
}

Film *Film::open(char *fileName, void *) {
	ZeroComicoEngine *game = g_engine;
	E3d::DisplayBase *displayObject = game->lucifer->displayObject;
	if (!displayObject) {
		return nullptr;
	}

	Common::SeekableReadStream *file = openGameStream(fileName);
	if (!file) {
		if (game->audioManager->missingFilmName != fileName) {
			warning("Film::open(): the movie '%s' cannot be found", fileName);
			game->audioManager->missingFilmName = fileName;
		}

		return nullptr;
	}

	Film *film = new Film();

	film->decoder = new Video::AVIDecoder();
	film->decoder->setSoundType(Audio::Mixer::kSFXSoundType);
	if (!film->decoder->loadStream(file)) {
		warning("Film::open(): the movie '%s' cannot be opened", fileName);
		delete film;

		return nullptr;
	}

	Graphics::PixelFormat format = toGraphicsFormat(displayObject->format);

	film->decoder->setOutputPixelFormat(format);
	film->frameImage = new GameImage();
	film->frameImage->surface = new Graphics::Surface();
	film->frameImage->surface->create(film->decoder->getWidth(), film->decoder->getHeight(), format);
	film->frameImage->width = film->decoder->getWidth();
	film->frameImage->height = film->decoder->getHeight();
	film->frameImage->setRect(0, 0, film->frameImage->width, film->frameImage->height, 1);
	film->escapeWasDown = game->keyInput->keyState[kKeyEscape] & kKeyDownMask;
	film->run();
	return film;
}

int Film::update(Film *film, int loop) {
	ZeroComicoEngine *game = g_engine;
	if (!film || !game->lucifer->displayObject) {
		return 0;
	}

	int escapeState = game->keyInput->keyState[kKeyEscape] & kKeyDownMask;
	bool escapePressed = escapeState && !film->escapeWasDown;

	film->escapeWasDown = escapeState;

	if (escapePressed) {
		return 0;
	}

	if (film->updateSample()) {
		if (!loop) {
			return 0;
		}

		film->seek(0);
		film->run();
	}

	film->frameImage->setRect(0, 0, game->lucifer->displayWidth, game->lucifer->displayHeight, 0);
	film->frameImage->blit(0);
	return 1;
}

void Film::close(Film *film) {
	if (film && g_engine->lucifer->displayObject) {
		film->stop();
		delete film;
	}
}

int Film::run() {
	decoder->start();
	return 0;
}

int Film::updateSample() {
	if (decoder->endOfVideo()) {
		return 1;
	}

	if (decoder->needsUpdate()) {
		const Graphics::Surface *frame = decoder->decodeNextFrame();
		Graphics::Surface *target = frameImage->surface;
		if (frame && frame->w == target->w && frame->h == target->h) {
			Graphics::crossBlit(static_cast<byte *>(target->getBasePtr(0, 0)), static_cast<const byte *>(frame->getBasePtr(0, 0)), target->pitch, frame->pitch, frame->w, frame->h, target->format, frame->format);
		}
	}

	return 0;
}

int Film::stop() {
	decoder->stop();
	return 0;
}

int Film::seek(int64 position) {
	if (position == 0) {
		return decoder->rewind() ? 0 : 1;
	}

	return decoder->seek(Audio::Timestamp((uint32)(position / kFilmUnitsPerMillisecond), 1000)) ? 0 : 1;
}

int EntityFilm::filmCallback(E3d::SensorSet *sensor, void *other, void *userPointer) {
	AudioManager *audio = g_engine->audioManager;
	EntityFilm *film = static_cast<EntityFilm *>(userPointer);
	EntityFilm *otherFilm = nullptr;

	if (!film) {
		warning("EntityFilm::filmCallback(): the sensor has no film");

		return 0;
	}

	if (other) {
		otherFilm = static_cast<EntityFilm *>(static_cast<E3d::SensorSet *>(other)->userPointer);
	}

	if (film->callback) {
		if (otherFilm) {
			film->callback(film->entity, film->userData, otherFilm->entity, otherFilm->userData, sensor->state);
		} else {
			film->callback(film->entity, film->userData, nullptr, nullptr, sensor->state);
		}
	}

	int result = audio->filmCallbackToggle ^ 1;

	audio->filmCallbackToggle ^= 1;
	return result;
}

void EntityFilm::setEnable(int mode, int enable) {
	if (!mode) {
		if (enable) {
			sensor->flags |= 1;
		} else {
			sensor->flags &= 0xFFFFFFFE;
		}
	}
}

void EntityFilm::getVector(Vec3 *out) {
	out->x = sensor->hitPoint.x;
	out->y = sensor->hitPoint.y;
	out->z = sensor->hitPoint.z;
}

} // End of namespace ZeroComico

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

struct ClassSlotRange {
	int first;
	int count;
};

struct ClassName {
	const char *name;
	int classId;
};

static const int kKnownClassCount = 7;
static const ClassSlotRange kClassSlotRanges[kKnownClassCount] = {
	{ 0, 1 },
	{ 1, 1 },
	{ 2, 6 },
	{ 8, 6 },
	{ 14, 8 },
	{ 22, 14 },
	{ 36, 2 }
};

static const ClassName kClassNames[] = {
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

static const int kPathBufferSize = 2048;
static const int kTokenBufferSize = 2048;
static const int kCombatCountdown = 560;
static const int kKeyEscape = 1;
static const int kKeyNumPad9 = 73;
static const int kKeyNumPad3 = 81;
static const int kKeyUp = 200;
static const int kKeyLeft = 203;
static const int kKeyRight = 205;
static const int kKeyDown = 208;
static const int kSpeechIndexDigits = 4;
static const int kSpeechPrefixLength = 5;
static const int kFilmUnitsPerMillisecond = 10000;
static const float kCombatMusicVolume = 60.0f;
static const float kCombatMusicFloor = 5.0f;
static const float kDefaultRampSpeed = 1.4285715f;
static const float kMasterVolumeStep = 2.0f;
static const float kMasterVolumeMinimum = 2.0f;
static const float kMasterVolumeMaximum = 100.0f;
static const char kCombatMusicName[] = "combat.mp3";

static uint32 doubleLowWord(float value) {
	double converted = (double)value;
	uint64 bits;

	memcpy(&bits, &converted, sizeof(bits));
	return (uint32)bits;
}

static void getClassSlotRange(int classId, int *first, int *count) {
	*first = 0;
	*count = AudioManager::kSlotCount;

	if (classId >= 0 && classId < kKnownClassCount) {
		*first = kClassSlotRanges[classId].first;
		*count = kClassSlotRanges[classId].count;
	}
}

static Common::SeekableReadStream *openGameStream(const char *path) {
	return SearchMan.createReadStreamForMember(JfxStream::withoutVirtualRoot(Common::Path(path, '/')));
}

static int getBus(const Sound *sound) {
	if (sound->_stream) {
		return kSoundBusMusic;
	}

	if (sound->_audioClass == AudioManager::kClassSpeech) {
		return kSoundBusSpeech;
	}

	return kSoundBusSfx;
}

static float getClassFactor(const Sound *sound, const AudioManager *audio) {
	if (sound->_audioClass < 0) {
		return 1.0f;
	}

	if (sound->_audioClass >= AudioManager::kClassCount) {
		warning("Sound: audio class %d is out of range", sound->_audioClass);

		return 1.0f;
	}

	return (float)((double)audio->_classVolume[sound->_audioClass] / 100.0);
}

static int computeChannelVolume(const Sound *sound, const AudioManager *audio, float volume) {
	return (int)(int64)(getClassFactor(sound, audio) * volume * audio->_masterVolume * 255.0f / 10000.0f);
}

static void getListenerPosition(World *world, Vec3 *position, const Vec3 **listener) {
	*listener = position;

	if (world->_currentCameraEntity) {
		world->_currentCameraEntity->getVector(position, 0);
	} else {
		*listener = nullptr;
	}
}

static Sound *createDefaultSound(ZeroComicoEngine *engine, AudioManager *audio) {
	return new Sound(engine, audio->_sampleMinVolume, audio->_sampleMaxVolume, audio->_sampleNearDistance, audio->_sampleFarDistance);
}

Sound::Sound(ZeroComicoEngine *engine) : _channel(-1), _audioClass(-1), _slot(-1), _loop(0), _sample(nullptr), _stream(nullptr), _baseVolume(100.0f), _nearDistance(0.0f),
	_farDistance(engine->metersToUnits(5.0f)), _minVolume(0.0f), _maxVolume(100.0f), _emitter(nullptr), _engine(engine) {
}

Sound::Sound(ZeroComicoEngine *engine, float minimumVolume, float maximumVolume, float nearLimit, float farLimit) : _channel(-1), _audioClass(-1), _slot(-1), _loop(0), _sample(nullptr), _stream(nullptr),
	_baseVolume(100.0f), _nearDistance(nearLimit), _farDistance(farLimit), _minVolume(minimumVolume), _maxVolume(maximumVolume), _emitter(nullptr), _engine(engine) {
}

int Sound::isEmpty() {
	return !_sample && !_stream;
}

void Sound::updateVolume() {
	AudioManager *audio = _engine->_audioManager;
	if (audio->_systemOpen && _channel >= 0) {
		if (_sample || _stream) {
			audio->_driver->setVolume(_channel, computeChannelVolume(this, audio, _baseVolume));
		}
	}
}

void Sound::setVolume(float volume) {
	AudioManager *audio = _engine->_audioManager;
	if (audio->_systemOpen && _channel >= 0) {
		if (_sample || _stream) {
			audio->_driver->setVolume(_channel, computeChannelVolume(this, audio, volume));
		}

		_baseVolume = volume;
	}
}

int Sound::load(char *path, int loopFlag, int mode) {
	AudioManager *audio = _engine->_audioManager;
	E3d::PathTools *paths = &_engine->_lucifer->_api->_paths;

	if (!audio->_systemOpen) {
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
	_loop = loopFlag;
	_channel = -1;

	if (mode == 1) {
		_sample = nullptr;

		if (isWave) {
			warning("Sound::load(): wave files are not supported ('%s')", fullPath.c_str());
		} else {
			Common::SeekableReadStream *file = openGameStream(fullPath.c_str());
			if (file) {
				_sample = audio->_driver->loadSample(file);
			}
		}

		if (_sample) {
			_engine->_debugLog->logError("Sample->Load(%d): %s", audio->_loadedSampleCount++, _name);

			if (loopFlag) {
				audio->_driver->setSampleLoopMode(_sample, kSoundLoopNormal);
			} else {
				audio->_driver->setSampleLoopMode(_sample, kSoundLoopOff);
			}

			_stream = nullptr;

			return _sample != nullptr;
		}

		_engine->_debugLog->logError("NON TROVO IL SAMPLE %s / %s", fullPath.c_str(), _name);

		return 0;
	}

	if (mode == 2) {
		Common::SeekableReadStream *file = openGameStream(fullPath.c_str());

		_stream = nullptr;

		if (file) {
			_stream = audio->_driver->openMusicStream(file, loopFlag != 0);
		}

		_sample = nullptr;

		if (_stream) {
			_engine->_debugLog->logError("Stream->Load(%d): %s", audio->_loadedSampleCount++, _name);

			return _stream != nullptr;
		}

		_engine->_debugLog->logError("NON TROVO IL SAMPLE %s / %s", fullPath.c_str(), _name);

		return 0;
	}

	return 0;
}

int Sound::getLength() {
	AudioManager *audio = _engine->_audioManager;
	if (!audio->_systemOpen) {
		return -1;
	}

	if (_sample) {
		return (int)audio->_driver->getSampleLength(_sample);
	}

	if (_stream) {
		return (int)audio->_driver->getStreamLength(_stream);
	}

	return -1;
}

int Sound::getDefaults(int *frequency, int *volume, int *pan, int *priority) {
	AudioManager *audio = _engine->_audioManager;
	if (!audio->_systemOpen) {
		return -1;
	}

	if (_sample) {
		return audio->_driver->getSampleDefaults(_sample, frequency, volume, pan, priority) ? 1 : 0;
	}

	return -1;
}

int Sound::getLoop() {
	return _loop;
}

int Sound::isPlaying() {
	AudioManager *audio = _engine->_audioManager;
	if (!audio->_systemOpen) {
		return 0;
	}

	if (_channel >= 0) {
		return audio->_driver->isPlaying(_channel) ? 1 : 0;
	}

	return 0;
}

void Sound::play(int loopFlag, int slotIndex) {
	AudioManager *audio = _engine->_audioManager;

	if (slotIndex >= AudioManager::kSlotCount) {
		warning("Sound::play(): slot %d is out of range", slotIndex);

		return;
	}

	if (slotIndex >= 0 && audio->_systemOpen) {
		_loop = loopFlag;

		if (audio->_slots[slotIndex]) {
			audio->_slots[slotIndex]->stop();
		}

		if (_sample) {
			if (loopFlag) {
				audio->_driver->setSampleLoopMode(_sample, kSoundLoopNormal);
			} else {
				audio->_driver->setSampleLoopMode(_sample, kSoundLoopOff);
			}

			_channel = audio->_driver->playSound(_sample, getBus(this));
		}

		if (_stream) {
			_channel = audio->_driver->playStream(_stream, getBus(this));
		}

		_slot = slotIndex;

		if (audio->_slots[slotIndex]) {
			audio->_slots[slotIndex]->stop();
		}

		audio->_slots[slotIndex] = this;
	}
}

void Sound::playPositioned(int loopFlag, int classId, Entity *emitterEntity) {
	AudioManager *audio = _engine->_audioManager;

	_audioClass = classId;

	if (!audio->_systemOpen) {
		return;
	}

	int classSlot = audio->nextClassSlot(classId);
	if (classSlot < 0) {
		warning("Sound::playPositioned(): audio class %d has no slots", classId);

		return;
	}

	if (audio->_slots[classSlot]) {
		audio->_slots[classSlot]->stop();
	}

	_loop = loopFlag;

	if (_sample) {
		if (loopFlag) {
			audio->_driver->setSampleLoopMode(_sample, kSoundLoopNormal);
		} else {
			audio->_driver->setSampleLoopMode(_sample, kSoundLoopOff);
		}

		_channel = audio->_driver->playSoundAttrib(_sample, -1, 0, -1, getBus(this));

		if (emitterEntity) {
			Vec3 position;
			const Vec3 *listener;

			_emitter = emitterEntity;
			getListenerPosition(&_engine->_world, &position, &listener);
			attenuateByDistance(listener);
		} else {
			updateVolume();
		}
	}

	if (_stream) {
		_channel = audio->_driver->playStream(_stream, getBus(this));
		updateVolume();
	}

	_slot = classSlot;
	audio->_slots[classSlot] = this;
}

void Sound::stop() {
	AudioManager *audio = _engine->_audioManager;
	if (audio->_systemOpen) {
		_loop = 0;

		if (_sample && _channel >= 0) {
			audio->_driver->stopSound(_channel);
		}

		if (_stream) {
			audio->_driver->stopStream(_stream);
		}

		if (_slot >= 0 && _slot < AudioManager::kSlotCount) {
			audio->_slots[_slot] = nullptr;
		}

		_channel = -1;
	}
}

void Sound::unload() {
	AudioManager *audio = _engine->_audioManager;
	if (audio->_systemOpen) {
		stop();

		if (_sample) {
			_engine->_debugLog->logError("Sample->Destroy(%d): %s", audio->_loadedSampleCount, _name);
			--audio->_loadedSampleCount;
			audio->_driver->freeSample(_sample);
			_sample = nullptr;
		}

		if (_stream) {
			_engine->_debugLog->logError("Stream->Destroy(%d): %s", audio->_loadedSampleCount, _name);
			--audio->_loadedSampleCount;
			audio->_driver->closeStream(_stream);
			_stream = nullptr;
		}

		_channel = -1;
	}
}

void Sound::attenuateByDistance(const Vec3 *listener) {
	if (_channel >= 0 && _emitter && _sample) {
		Vec3 position;
		Vec3 difference;

		_emitter->getVector(&position, 0);

		if (!listener) {
			warning("Sound::attenuateByDistance(): no listener position");

			return;
		}

		Vec3::subtract(&difference, listener, &position);

		float distance = (float)Vec3::length(&difference);

		distance = distance - _nearDistance;

		float range = _farDistance - _nearDistance;
		float ratio = 0.0f;

		if (range == 0.0f) {
			warning("Sound::attenuateByDistance(): the near and far distances are equal");
		} else {
			ratio = distance / range;
		}

		float volume = (_maxVolume - _minVolume) * (1.0f - ratio) + _minVolume;

		if (range < distance) {
			volume = _minVolume;
		}

		if (distance < 0.0f) {
			volume = _maxVolume;
		}

		setVolume(volume);
	}
}

EnvSound::EnvSound(ZeroComicoEngine *engine, const char *soundName) : _sound(nullptr), _kind(0), _flag2d(0), _loop(0), _enabled(1), _off(0), _nearRange(0.0f), _farRange(engine->metersToUnits(10.0f)),
	_minVolume(0.0f), _maxVolume(100.0f), _timeRangeMin((float)(int)(int64)(float)(1.0 * engine->_gameTick->_ticksPerSecond)),
	_timeRangeMax((float)(int)(int64)(float)(10.0 * engine->_gameTick->_ticksPerSecond)), _times(0), _rampSpeedUp(kDefaultRampSpeed),
	_rampSpeedDown(kDefaultRampSpeed), _entity(nullptr), _pivot(0.0f, 0.0f, 0.0f), _engine(engine) {
	setName(soundName);
}

EnvSound::~EnvSound() {
	_sound = nullptr;
	_entity = nullptr;
}

int EnvSound::resolveSample(char *sampleName) {
	AudioManager *audio = _engine->_audioManager;

	_sound = audio->findSample(sampleName, 0);
	if (!_sound) {
		_sound = audio->loadSample(sampleName, "sound", 0);
	}

	return _sound != nullptr;
}

int EnvSound::parse(World *world, TextStream *stream, const char *inlineText) {
	TextStream localStream(_engine->_textContext);
	TextStream *source = stream;
	char token[kTokenBufferSize];
	char sampleName[kTokenBufferSize];
	bool finished = false;

	_engine->_progressCounter += 2;

	if (inlineText) {
		localStream.openMemory(inlineText, -1);
		source = &localStream;
	}

	while (!finished && source->getToken(token) >= 0) {
		if (scumm_stricmp(token, "}") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "{") == 0) {
		} else if (scumm_stricmp(token, "Ranges") == 0) {
			source->readFloat(&_nearRange, 0);
			source->readFloat(&_farRange, 0);
			_nearRange = _engine->metersToUnits(_nearRange);
			_farRange = _engine->metersToUnits(_farRange);
		} else if (scumm_stricmp(token, "Volumes") == 0) {
			source->readFloat(&_minVolume, 0);
			source->readFloat(&_maxVolume, 0);
		} else if (scumm_stricmp(token, "Volume") == 0) {
			source->readFloat(&_maxVolume, 0);
		} else if (scumm_stricmp(token, "TimeRanges") == 0) {
			source->readFloat(&_timeRangeMin, 0);
			source->readFloat(&_timeRangeMax, 0);
		} else if (scumm_stricmp(token, "Times") == 0) {
			source->readInt(&_times, 0);
		} else if (scumm_stricmp(token, "RampsSpeed") == 0) {
			source->readFloat(&_rampSpeedUp, 0);
			source->readFloat(&_rampSpeedDown, 0);
		} else if (scumm_stricmp(token, "entity") == 0) {
			int32 result = source->getToken(sampleName);
			if (result < 0) {
				return _engine->_debugLog->logError("Errore nel parsing %d", DebugLog::parseErrorCode(result));
			}

			_entity = world->_scene->findEntity(sampleName);
			if (!_entity) {
				_engine->_debugLog->showMessage("ENVSOUND %s: Non trovo l'entita' %s", _name, sampleName);
			}
		} else if (scumm_stricmp(token, "Pivot") == 0) {
			source->readFloat(&_pivot._x, 0);
			source->readFloat(&_pivot._y, 0);
			source->readFloat(&_pivot._z, 0);
		} else if (scumm_stricmp(token, "Loop") == 0) {
			_loop = 1;
		} else if (scumm_stricmp(token, "In") == 0 || scumm_stricmp(token, "Run") == 0 || scumm_stricmp(token, "Emitter") == 0) {
			int newKind = kKindEmitter;

			if (scumm_stricmp(token, "In") == 0) {
				newKind = kKindIn;
			} else if (scumm_stricmp(token, "Run") == 0) {
				newKind = kKindRun;
			}

			int32 result = source->getToken(sampleName);
			if (result < 0) {
				return _engine->_debugLog->logError("Errore nel parsing %d", DebugLog::parseErrorCode(result));
			}

			_kind = newKind;

			if (!resolveSample(sampleName) && _engine->_audioManager->_systemOpen) {
				_engine->_debugLog->showMessage("ENVSOUND %s: Non trovo il sample %s", _name, sampleName);
			}
		} else if (scumm_stricmp(token, "3d") == 0) {
			_flag2d = 0;
		} else if (scumm_stricmp(token, "2d") == 0) {
			_flag2d = 1;
		} else if (scumm_stricmp(token, "off") == 0) {
			_off = 1;
			_enabled = 0;
		}
	}

	return 1;
}

void EnvSound::rampVolume(Sound *target, float volume) {
	if (target->_baseVolume < volume) {
		target->_baseVolume = target->_baseVolume + _rampSpeedUp;
		if (target->_baseVolume > volume) {
			target->_baseVolume = volume;
		}

		target->setVolume(target->_baseVolume);
	}

	if (target->_baseVolume > volume) {
		target->_baseVolume = target->_baseVolume - _rampSpeedDown;
		if (target->_baseVolume < volume) {
			target->_baseVolume = volume;
		}

		target->setVolume(target->_baseVolume);
	}
}

void EnvSound::setEnabled(int enable) {
	if (enable) {
		update(nullptr, 1);
	} else if (_sound) {
		_sound->setVolume(0.0f);
		_sound->stop();
	}

	_enabled = enable;
}

void EnvSound::update(const Vec3 *listener, int start) {
	if (!_sound || !_enabled) {
		return;
	}

	if (_kind == kKindIn) {
		if (start) {
			_sound->playPositioned(_loop, AudioManager::kClassEnvSounds, nullptr);
			_sound->setVolume(_minVolume);
		}

		rampVolume(_sound, _maxVolume);
	} else if (_kind == kKindEmitter) {
		if (start) {
			_sound->playPositioned(_loop, AudioManager::kClassEnvSounds, nullptr);
			_sound->setVolume(0.0f);
		}

		if (_entity && listener) {
			Vec3 position;
			Vec3 difference;

			_entity->getVector(&position, 0);

			if (_flag2d == 1) {
				position._y = listener->_y;
			}

			Vec3::subtract(&difference, listener, &position);

			float distance = (float)Vec3::length(&difference);

			distance = distance - _nearRange;

			float range = _farRange - _nearRange;
			float ratio = 0.0f;

			if (range == 0.0f) {
				warning("EnvSound::update(): the near and far ranges of '%s' are equal", _name);
			} else {
				ratio = distance / range;
			}

			float volume = (_maxVolume - _minVolume) * (1.0f - ratio) + _minVolume;

			if (range < distance) {
				volume = _minVolume;
			}

			if (distance < 0.0f) {
				volume = _maxVolume;
			}

			_sound->setVolume(volume);
		}
	}
}

EnvSoundSet::EnvSoundSet() : _room(nullptr), _startPending(0), _musicVolume(100.0f), _chSoundCount(0), _engine(g_engine) {
	memset(_musicPath, 0, sizeof(_musicPath));
	memset((void *)_chSounds, 0, sizeof(_chSounds));
}

void EnvSoundSet::clear() {
	EnvSound *next;

	for (EnvSound *current = static_cast<EnvSound *>(_envSounds._first); current; current = next) {
		next = static_cast<EnvSound *>(current->_next);
		delete current;
	}

	_envSounds.clear();
	memset(_musicPath, 0, sizeof(_musicPath));
	memset((void *)_chSounds, 0, sizeof(_chSounds));
	_startPending = 0;
	_chSoundCount = 0;
}

void EnvSoundSet::update(World *world) {
	int start = _startPending;
	Vec3 position;
	const Vec3 *listener;

	getListenerPosition(world, &position, &listener);

	for (EnvSound *current = static_cast<EnvSound *>(_envSounds._first); current; current = static_cast<EnvSound *>(current->_next)) {
		current->update(listener, start);
	}

	_startPending = 0;
}

EnvSound *EnvSoundSet::findEnvSound(const char *soundName) {
	return static_cast<EnvSound *>(_envSounds.find(soundName));
}

int EnvSoundSet::parseKeyword(Room *owner, World *world, TextStream *stream, const char *keyword) {
	AudioManager *audio = _engine->_audioManager;
	char token[kTokenBufferSize];

	_room = owner;

	if (scumm_stricmp(keyword, "music:") == 0) {
		stream->getToken(token);

		if (_engine->_allInRoot) {
			Common::strlcpy(_musicPath, token, sizeof(_musicPath));
		} else {
			snprintf(_musicPath, sizeof(_musicPath), "%s/music/%s", _engine->_gamePath, token);
		}

		if (!stream->readFloat(&_musicVolume, 1)) {
			_musicVolume = audio->_classVolumeDefault[0];
		}
	} else if (scumm_stricmp(keyword, "chsound") == 0) {
		if (_chSoundCount >= kMaxChSounds) {
			warning("EnvSoundSet::parseKeyword(): more than %d character sounds", (int)kMaxChSounds);

			return 0;
		}

		ChSoundEntry *entry = &_chSounds[_chSoundCount];

		stream->getToken(token);
		Common::strlcpy(entry->_name, token, sizeof(entry->_name));
		stream->readInt(&entry->_index, 0);
		stream->getToken(token);

		Sound *found = audio->findSample(token, 0);
		if (!found) {
			found = audio->loadSample(token, "sound/steps", 0);
		}

		if (!found && audio->_systemOpen) {
			_engine->_debugLog->showMessage("chsound %s: Non trovo il sample %s", entry->_name, token);
		}

		entry->_sample = found;
		++_chSoundCount;
	} else if (scumm_stricmp(keyword, "envsound") == 0) {
		stream->getToken(token);

		EnvSound *envSound = findEnvSound(token);
		bool created = false;

		if (!envSound) {
			envSound = new EnvSound(_engine, token);
			created = true;
		}

		if (!envSound->parse(world, stream, nullptr)) {
			if (created) {
				delete envSound;
			} else {
				warning("EnvSoundSet::parseKeyword(): the environment sound '%s' was defined twice and the second definition is not valid", envSound->_name);
			}

			return 0;
		}

		if (!created) {
			warning("EnvSoundSet::parseKeyword(): the environment sound '%s' is defined twice", envSound->_name);
		} else if (envSound->_sound) {
			_envSounds.append(envSound, nullptr);
		} else {
			delete envSound;
		}
	}

	return 1;
}

int EnvSoundSet::activate() {
	AudioManager *audio = _engine->_audioManager;

	audio->setMusic(_musicPath, _musicVolume, 0);

	if (audio->_currentEnvSoundSet != this) {
		audio->stopClassSounds(AudioManager::kClassEnvSounds);
		_startPending = 1;

		for (int i = 0; i < _chSoundCount; ++i) {
			ChSoundEntry *entry = &_chSounds[i];
			if (!entry->_character) {
				entry->_character = static_cast<Character *>(_engine->_world._characters.find(entry->_name));
			}

			if (entry->_character) {
				if (entry->_index < 0 || entry->_index >= 16) {
					warning("EnvSoundSet::activate(): character sound index %d is out of range", entry->_index);
				} else {
					entry->_character->_samples[entry->_index] = entry->_sample;
				}
			}
		}
	}

	audio->_currentEnvSoundSet = this;
	return 1;
}

AudioManager::AudioManager(ZeroComicoEngine *engine) : _musicChangePending(0), _sampleNearDistance(0.0f), _sampleFarDistance(0.0f), _sampleMinVolume(0.0f), _sampleMaxVolume(0.0f),
	_music(engine), _volumeDirtyToken(0.0f), _masterVolume(0.0f), _musicRampStep(0.0f), _musicTargetVolume(0.0f), _combatSavedVolume(0.0f), _driver(nullptr), _systemOpen(0),
	_loadedSampleCount(0), _combatCounter(0), _currentEnvSoundSet(nullptr), _pushedMusicVolume(0.0f), _pushedMasterVolume(0.0f), _pushedMusicSet(nullptr), _combatFadeStep(0.0f),
	_filmCallbackToggle(0), _engine(engine) {
	_nextMusicPath[0] = 0;
	_currentMusicPath[0] = 0;
	_lastMusicPath[0] = 0;
	_pushedMusicPath[0] = 0;
	_combatRestoreMusic[0] = 0;
	memset(_classSlotCounter, 0, sizeof(_classSlotCounter));
	memset(_requestedVolume, 0, sizeof(_requestedVolume));
	memset(_classVolume, 0, sizeof(_classVolume));
	memset(_classVolumeStack, 0, sizeof(_classVolumeStack));
	memset(_classVolumeDefault, 0, sizeof(_classVolumeDefault));
	memset(_slots, 0, sizeof(_slots));
	reset();
}

void AudioManager::closeSystem() {
	if (_systemOpen) {
		_driver->stopAllChannels();
		_driver->close();
	}
}

int AudioManager::initSystem(int deviceIndex, int mode) {
	int rate = 44100;

	_engine->_debugLog->logError("AUDIO SYSTEM: %d,%d,%d, res: %d", deviceIndex, mode, (int)kSlotCount, 1);

	if (mode == 1 || mode == 2) {
		rate = 22050;
	}

	_engine->_debugLog->logError("AUDIO SYSTEM: freq: %d, mix_res: %d", rate, 1);
	_systemOpen = 1;

	if (!_driver->init(g_system->getMixer(), kMaxChannels, mode)) {
		_systemOpen = 0;
	}

	return _systemOpen;
}

Sound *AudioManager::findSample(const char *name, int second) {
	E3d::PathTools *paths = &_engine->_lucifer->_api->_paths;
	const char *path = name;
	if (scumm_stricmp(paths->getExtension(path), ".wav") != 0) {
		path = paths->replaceExtension(path, ".mp3");
	}

	const char *baseName = paths->getFileName(path);

	if (second) {
		return static_cast<Sound *>(_samplesSecond.find(baseName));
	}

	return static_cast<Sound *>(_samples.find(baseName));
}

int AudioManager::unloadSample(const char *name, int second) {
	if (!_systemOpen) {
		return 1;
	}

	Sound *found = findSample(name, second);
	if (!found) {
		return 0;
	}

	found->stop();
	found->unload();

	if (second) {
		_samplesSecond.remove(found);
	} else {
		_samples.remove(found);
	}

	delete found;
	return 1;
}

Sound *AudioManager::loadSample(const char *name, const char *directory, int second) {
	if (!_systemOpen) {
		return nullptr;
	}

	Sound *found = findSample(name, second);
	if (!found) {
		char buffer[kPathBufferSize];

		found = createDefaultSound(_engine, this);
		snprintf(buffer, sizeof(buffer), "%s/%s/%s", _engine->_gamePath, directory, name);

		if (!found->load(buffer, 0, 1)) {
			_engine->_debugLog->logError("error reading sample %s", name);
			delete found;

			return nullptr;
		}

		if (second) {
			_samplesSecond.append(found, nullptr);
		} else {
			_samples.append(found, nullptr);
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
		if (_slots[i]) {
			_slots[i]->updateVolume();
		}
	}
}

int AudioManager::saveState(Common::WriteStream *stream) {
	E3d::PathTools *paths = &_engine->_lucifer->_api->_paths;
	char buffer[kPathBufferSize];

	for (NamedNode *roomNode = _engine->_world._rooms._first; roomNode; roomNode = roomNode->_next) {
		Room *room = static_cast<Room *>(roomNode);
		for (NamedNode *soundNode = room->_soundSet._envSounds._first; soundNode; soundNode = soundNode->_next) {
			if (!static_cast<EnvSound *>(soundNode)->_enabled) {
				stream->writeString(Common::String::format("esnd_off: %s %s\n", room->_name, soundNode->_name));
			}
		}
	}

	const char *setName = "none";

	if (_currentEnvSoundSet && _currentEnvSoundSet->_room) {
		setName = _currentEnvSoundSet->_room->_name;
	}

	stream->writeString(Common::String::format("cur_esndset: %s\n", setName));

	const char *musicName = _currentMusicPath;
	float volume = _musicTargetVolume;

	snprintf(buffer, sizeof(buffer), "%s/music/%s", _engine->_gamePath, kCombatMusicName);

	if (scumm_stricmp(_currentMusicPath, buffer) != 0) {
		musicName = _lastMusicPath;
		volume = _combatSavedVolume;
	}

	stream->writeString(Common::String::format("cur_music: \"%s\" %d\n", paths->getFileName(musicName), (int)doubleLowWord(volume)));
	stream->writeString("music_end.\n");
	return 1;
}

int AudioManager::loadState(TextStream *stream) {
	World *world = &_engine->_world;
	char token[kTokenBufferSize];
	char setName[kTokenBufferSize];
	char musicName[kTokenBufferSize];
	char roomName[kTokenBufferSize];
	char soundName[kTokenBufferSize];
	float volume = kCombatMusicVolume;
	bool finished = false;

	setName[0] = 0;
	musicName[0] = 0;

	for (NamedNode *roomNode = world->_rooms._first; roomNode; roomNode = roomNode->_next) {
		for (NamedNode *soundNode = static_cast<Room *>(roomNode)->_soundSet._envSounds._first; soundNode; soundNode = soundNode->_next) {
			static_cast<EnvSound *>(soundNode)->_enabled = 1;
		}
	}

	while (!finished && stream->getToken(token) >= 0) {
		if (scumm_stricmp(token, "esnd_off:") == 0) {
			int32 result = stream->getToken(roomName);
			if (result < 0) {
				return _engine->_debugLog->logError("Errore nel parsing %d", result);
			}

			result = stream->getToken(soundName);
			if (result < 0) {
				return _engine->_debugLog->logError("Errore nel parsing %d", result);
			}

			Room *room = static_cast<Room *>(world->_rooms.find(roomName));
			if (room) {
				EnvSound *envSound = room->_soundSet.findEnvSound(soundName);
				if (envSound) {
					envSound->_enabled = 0;
				}
			}
		} else if (scumm_stricmp(token, "cur_esndset:") == 0) {
			int32 result = stream->getToken(setName);
			if (result < 0) {
				return _engine->_debugLog->logError("Errore nel parsing %d", result);
			}
		} else if (scumm_stricmp(token, "cur_music:") == 0) {
			int32 result = stream->getToken(musicName);
			if (result < 0) {
				return _engine->_debugLog->logError("Errore nel parsing %d", result);
			}

			stream->readFloat(&volume, 0);
		} else {
			finished = scumm_stricmp(token, "music_end.") == 0;
		}
	}

	Room *current = static_cast<Room *>(world->_rooms.find(setName));
	if (current) {
		_currentEnvSoundSet = nullptr;
		current->_soundSet.activate();
		_currentEnvSoundSet = nullptr;

		return current->_soundSet.activate();
	}

	return 0;
}

void AudioManager::pushClassVolume(int classId, float volume) {
	if (classId < 0 || classId >= kClassCount) {
		warning("AudioManager::pushClassVolume(): audio class %d is out of range", classId);

		return;
	}

	_classVolumeStack[classId] = _classVolume[classId];
	_classVolume[classId] = volume;
	_volumeDirtyToken = -1.0f;

	for (int i = 0; i < kSlotCount; ++i) {
		if (_slots[i]) {
			_slots[i]->updateVolume();
		}
	}
}

void AudioManager::popClassVolume(int classId) {
	if (classId < 0 || classId >= kClassCount) {
		warning("AudioManager::popClassVolume(): audio class %d is out of range", classId);

		return;
	}

	_classVolume[classId] = _classVolumeStack[classId];
	_volumeDirtyToken = -1.0f;
}

int AudioManager::destroyMusic() {
	if (!_music.isEmpty()) {
		_music.unload();
	}

	reset();
	return 1;
}

void AudioManager::reset() {
	Sound *next;

	_engine->_debugLog->logError("AUDIO REF COUNTER PRIMA DELLA DISTRUZIONE: %d", _loadedSampleCount);

	for (Sound *current = static_cast<Sound *>(_samples._first); current; current = next) {
		next = static_cast<Sound *>(current->_next);
		current->unload();
		delete current;
	}

	_samples.clear();

	for (Sound *current = static_cast<Sound *>(_samplesSecond._first); current; current = next) {
		next = static_cast<Sound *>(current->_next);
		current->unload();
		delete current;
	}

	_samplesSecond.clear();
	_engine->_debugLog->logError("AUDIO REF COUNTER DOPO  DELLA DISTRUZIONE: %d", _loadedSampleCount);
	memset(_classVolume, 0, sizeof(_classVolume));
	memset(_classVolumeStack, 0, sizeof(_classVolumeStack));

	for (int i = 0; i < kClassCount; ++i) {
		_classVolumeDefault[i] = 100.0f;
		_requestedVolume[i] = 100.0f;
		_classVolume[i] = 100.0f;
	}

	_requestedVolume[0] = 100.0f;
	memset(_classSlotCounter, 0, sizeof(_classSlotCounter));
	memset(_slots, 0, sizeof(_slots));
	_musicTargetVolume = 0.0f;
	_volumeDirtyToken = -100.0f;
	_musicChangePending = 0;
	_nextMusicPath[0] = 0;
	_currentMusicPath[0] = 0;
	_masterVolume = 100.0f;
	_musicRampStep = 4.0f;
	_lastMusicPath[0] = 0;
	_combatSavedVolume = kCombatMusicVolume;
	_combatCounter = 0;
	_combatFadeStep = 2.0f;
	_engine->_combatMusicActive = 0;
	_sampleMinVolume = 0.0f;
	_sampleMaxVolume = 100.0f;
	_sampleNearDistance = 0.0f;
	_sampleFarDistance = _engine->metersToUnits(10.0f);
}

void AudioManager::setMusic(const char *path, float volume, int immediate) {
	char buffer[kPathBufferSize];

	if (!_systemOpen) {
		return;
	}

	if (immediate) {
		if (!path) {
			warning("AudioManager::setMusic(): no music path for an immediate change");

			return;
		}

		Common::strlcpy(_nextMusicPath, path, sizeof(_nextMusicPath));
		_music._baseVolume = 0.0f;
		_musicChangePending = 1;
		update(1);
		_musicChangePending = 0;
		_musicTargetVolume = volume;
		_requestedVolume[0] = volume;
		_music.setVolume(volume);

		return;
	}

	snprintf(buffer, sizeof(buffer), "%s/music/%s", _engine->_gamePath, kCombatMusicName);

	if (scumm_stricmp(_currentMusicPath, buffer) != 0) {
		if (!path) {
			warning("AudioManager::setMusic(): no music path");
		} else if (*path) {
			Common::strlcpy(_lastMusicPath, path, sizeof(_lastMusicPath));
		}
	} else {
		path = _lastMusicPath;
		volume = _combatSavedVolume;
		_musicChangePending = 0;
	}

	_requestedVolume[0] = volume;

	if (!_musicChangePending && (!path || *path)) {
		if (path && scumm_stricmp(path, _currentMusicPath) != 0) {
			Common::strlcpy(_nextMusicPath, path, sizeof(_nextMusicPath));
			_musicChangePending = 1;
		} else {
			_musicTargetVolume = volume;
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
		index = _classSlotCounter[classId];
		_classSlotCounter[classId] = index + 1;
		if (_classSlotCounter[classId] >= count) {
			_classSlotCounter[classId] = 0;
		}

		++attempts;

		Sound *candidate = _slots[index + first];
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

	if (!_systemOpen) {
		return;
	}

	getClassSlotRange(classId, &first, &count);

	for (int i = first; i < first + count; ++i) {
		if (_slots[i]) {
			_slots[i]->stop();
			_slots[i] = nullptr;
		}
	}
}

void AudioManager::update(int immediate) {
	uint8 *keys = _engine->_keyInput->_keyState;

	if (!_systemOpen) {
		return;
	}

	if (!immediate && _currentEnvSoundSet) {
		_currentEnvSoundSet->update(&_engine->_world);
	}

	if ((keys[kKeyNumPad3] & kKeyDownMask) != 0) {
		_masterVolume = (float)((double)_masterVolume - kMasterVolumeStep);
		if (_masterVolume < kMasterVolumeMinimum) {
			_masterVolume = kMasterVolumeMinimum;
		}
	}

	if ((keys[kKeyNumPad9] & kKeyDownMask) != 0) {
		_masterVolume = (float)((double)_masterVolume + kMasterVolumeStep);
		if (_masterVolume > kMasterVolumeMaximum) {
			_masterVolume = kMasterVolumeMaximum;
		}
	}

	if (_musicChangePending) {
		if (!_music.isEmpty()) {
			_musicTargetVolume = 0.0f;
		}

		if (_music._baseVolume == 0.0f || _music.isEmpty()) {
			_music.updateVolume();
			_music.unload();
			_music.setVolume(0.0f);
			_music.load(_nextMusicPath, 1, 2);
			_music.playPositioned(1, kClassMusic, nullptr);
			Common::strlcpy(_currentMusicPath, _nextMusicPath, sizeof(_currentMusicPath));
			_nextMusicPath[0] = 0;
			_musicChangePending = 0;
			_musicTargetVolume = _requestedVolume[0];
		}
	}

	if (!immediate) {
		if (!_music.isEmpty() && _music._baseVolume < (double)_musicTargetVolume) {
			_music._baseVolume = (float)((double)_music._baseVolume + (double)_musicRampStep);
			if (_music._baseVolume > (double)_musicTargetVolume) {
				_music._baseVolume = _musicTargetVolume;
			}

			_music.setVolume(_music._baseVolume);
		}

		if (!_music.isEmpty() && _music._baseVolume > (double)_musicTargetVolume) {
			_music._baseVolume = (float)((double)_music._baseVolume - (double)_musicRampStep);
			if (_music._baseVolume < 0.0f) {
				_music._baseVolume = 0.0f;
			}

			_music.setVolume(_music._baseVolume);
		}
	}

	if (_volumeDirtyToken != _masterVolume) {
		for (int i = 0; i < kSlotCount; ++i) {
			if (_slots[i]) {
				_slots[i]->updateVolume();
			}
		}

		_volumeDirtyToken = _masterVolume;
	}

	updatePositional(&_engine->_world);
}

void AudioManager::updatePositional(World *world) {
	Vec3 position;
	const Vec3 *listener;

	getListenerPosition(world, &position, &listener);

	if (_slots[2]) {
		_slots[2]->attenuateByDistance(listener);
	}
}

int AudioManager::parseKeyword(TextStream *stream, const char *keyword) {
	char token[kTokenBufferSize];

	if (scumm_stricmp(keyword, "SetDefaultVolume") == 0) {
		stream->getToken(token);

		int classId = findClassId(token);
		if (classId >= 0) {
			stream->readFloat(&_classVolumeDefault[classId], 0);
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
	char buffer[kPathBufferSize];

	if (_engine->_combatMusicDisabled) {
		return;
	}

	if (_engine->_doorSequenceRunning) {
		enable = 0;
	}

	if (_engine->_combatMusicActive == enable) {
		return;
	}

	if (enable) {
		snprintf(buffer, sizeof(buffer), "%s/music/%s", _engine->_gamePath, kCombatMusicName);

		if (scumm_stricmp(_currentMusicPath, buffer) != 0) {
			Common::strlcpy(_combatRestoreMusic, _currentMusicPath, sizeof(_combatRestoreMusic));
			_combatSavedVolume = _musicTargetVolume;
		}

		setMusic(buffer, kCombatMusicVolume, 1);
		_engine->_combatMusicActive = enable;
		_combatCounter = kCombatCountdown;
		_combatFadeStep = (float)((double)_musicTargetVolume / (double)kCombatCountdown);
	} else if (_combatCounter < 0 || _engine->_doorSequenceRunning) {
		setMusic(_combatRestoreMusic, _combatSavedVolume, 0);
		_engine->_combatMusicActive = 0;
	} else {
		--_combatCounter;
		_musicTargetVolume = (float)((double)_musicTargetVolume - (double)_combatFadeStep);
		if (_musicTargetVolume < kCombatMusicFloor) {
			_musicTargetVolume = kCombatMusicFloor;
		}
	}
}

SpeechSpeaker::SpeechSpeaker() : _entryCount(0), _entries(new SpeechEntry[kMaxEntries]), _engine(g_engine) {
	_name[0] = 0;
	memset((void *)_entries, 0, kMaxEntries * sizeof(SpeechEntry));
}

SpeechSpeaker::~SpeechSpeaker() {
	for (int i = 0; i < _entryCount; ++i) {
		delete[] _entries[i].text;
		delete _entries[i].sample;
	}

	delete[] _entries;
	_entries = nullptr;
}

void SpeechSpeaker::clear() {
	for (int i = 0; i < _entryCount; ++i) {
		delete[] _entries[i].text;

		if (_entries[i].sample) {
			_entries[i].sample->unload();
			delete _entries[i].sample;
		}

		_entries[i].text = nullptr;
		_entries[i].sample = nullptr;
	}

	_name[0] = 0;
	_entryCount = 0;
}

void SpeechSpeaker::unloadSample(int index) {
	if (index < 0 || index >= kMaxEntries) {
		warning("SpeechSpeaker::unloadSample(): line %d is out of range", index);

		return;
	}

	Sound *found = _entries[index].sample;
	if (found) {
		found->unload();
		delete found;
		_entries[index].sample = nullptr;
	}
}

Sound *SpeechSpeaker::loadSample(int index) {
	Sound *created = createDefaultSound(_engine, _engine->_audioManager);
	char buffer[kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "%s/speech/%s/%s%04d.mp3", _engine->_gamePath, _engine->_mainplaceName, _name, index);

	if (created->load(buffer, 0, 1)) {
		return created;
	}

	_engine->_debugLog->logError("error reading speech sample: %s", buffer);
	delete created;
	return nullptr;
}

Speech::Speech(ZeroComicoEngine *owner) : _testSpeaker(0), _testLine(0), _testModeEnabled(1), _engine(owner) {
	_traceBuffer[0] = 0;
	_filePath[0] = 0;
	memset(_testPreviousKey, 0, sizeof(_testPreviousKey));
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
	uint8 *keys = _engine->_keyInput->_keyState;
	bool changed = false;

	if (!_testPreviousKey[0]) {
		changed = (keys[kKeyRight] & kKeyDownMask) != 0;
	}

	_testPreviousKey[0] = keys[kKeyRight] & kKeyDownMask;

	if (!_testPreviousKey[1] && (keys[kKeyLeft] & kKeyDownMask) != 0) {
		_testLine -= 2;
		if (_testLine < 0) {
			_testLine = 0;
		}

		changed = true;
	}

	_testPreviousKey[1] = keys[kKeyLeft] & kKeyDownMask;

	if (!_testPreviousKey[2] && (keys[kKeyUp] & kKeyDownMask) != 0) {
		changed = true;
		_testLine = 0;
		++_testSpeaker;

		if (_testSpeaker >= kMaxSpeakers || !_speakers[_testSpeaker]._name[0]) {
			--_testSpeaker;
		}
	}

	_testPreviousKey[2] = keys[kKeyUp] & kKeyDownMask;

	if (!_testPreviousKey[3] && (keys[kKeyDown] & kKeyDownMask) != 0) {
		changed = true;
		_testLine = 0;
		--_testSpeaker;

		if (_testSpeaker < 0 || !_speakers[_testSpeaker]._name[0]) {
			++_testSpeaker;
		}
	}

	_testPreviousKey[3] = keys[kKeyDown] & kKeyDownMask;

	if (!changed || !_testModeEnabled) {
		return;
	}

	SpeechSpeaker *speaker = &_speakers[_testSpeaker];

	if (_testLine) {
		const char *previousText = speaker->_entries[_testLine - 1].text;
		if (previousText) {
			char digits[kSpeechIndexDigits + 1];

			memcpy(digits, previousText + 1, kSpeechIndexDigits);
			digits[kSpeechIndexDigits] = 0;
			speaker->unloadSample(atoi(digits));
		}
	}

	bool proceed = _testLine < speaker->_entryCount;
	if (!proceed) {
		_testLine = 0;
		++_testSpeaker;
		proceed = _testSpeaker < kMaxSpeakers && _speakers[_testSpeaker]._name[0];
	}

	if (proceed) {
		speaker = &_speakers[_testSpeaker];

		Character *character = static_cast<Character *>(_engine->_world._characters.find(speaker->_name));
		if (!character) {
			warning("Speech::updateTestMode(): no character named '%s'", speaker->_name);

			return;
		}

		char *text = speaker->_entries[_testLine].text;
		if (!text) {
			warning("Speech::updateTestMode(): line %d of '%s' has no text", _testLine, speaker->_name);

			return;
		}

		character->stopSay();
		character->say(text, 0, 0);
		Layer::printfColored(_engine->_characterCombat->_sayOverlay, 5.0f, 60.0f, (int)character->_speechColor, "%s: \"%s\"", character->_name, text);
		++_testLine;
	} else {
		_testModeEnabled = 0;
	}
}

int Speech::resetSpeakers() {
	for (int i = 0; i < kMaxSpeakers && _speakers[i]._name[0]; ++i) {
		_speakers[i].clear();
	}

	if (_engine->_speechTracing) {
		snprintf(_filePath, sizeof(_filePath), "%s/%s/gameplay/%s%s", _engine->_gamePath, _engine->_mainplaceName, "speech", _engine->_scriptExtension);
		trace("//SpeechTracer File Map!MainPlace: %s ... %s // %s \n//------------------------\n\n", _engine->_mainplaceName, "Sep 28 2001", "11:20:54");
	}

	return 1;
}

void Speech::clearSpeakers() {
	for (int i = 0; i < kMaxSpeakers && _speakers[i]._name[0]; ++i) {
		_speakers[i].clear();
	}
}

int Speech::trace(const char *format, ...) {
	va_list arguments;

	va_start(arguments, format);

	if (_engine->_speechTracing) {
		vsnprintf(_traceBuffer, sizeof(_traceBuffer), format, arguments);
	}

	va_end(arguments);
	return 1;
}

int Speech::findTextIndex(SpeechSpeaker *speaker, const char *text) {
	int skip = 0;

	if (!_engine->_speechTracing) {
		skip = kSpeechPrefixLength;
	}

	for (int i = 0; i < speaker->_entryCount; ++i) {
		const char *entryText = speaker->_entries[i].text;
		if (entryText && scumm_stricmp(entryText + skip, text) == 0) {
			return i;
		}
	}

	return -1;
}

int Speech::registerText(const char *speakerName, char *text) {
	if (!text || !*text || !TextStream::firstToken(_engine->_textContext, text)) {
		return 0;
	}

	SpeechSpeaker *speaker = findSpeaker(speakerName);
	if (!speaker) {
		return 0;
	}

	int index = findTextIndex(speaker, text);
	if (index >= 0) {
		if (!_engine->_speechTracing) {
			snprintf(_traceBuffer, sizeof(_traceBuffer), "_%04d%s", index, text);
			memcpy(text, _traceBuffer, strlen(_traceBuffer) + 1);
		}
	} else {
		index = speaker->_entryCount;
		if (index >= SpeechSpeaker::kMaxEntries) {
			warning("Speech::registerText(): the speaker '%s' has more than %d lines", speaker->_name, (int)SpeechSpeaker::kMaxEntries);

			return 0;
		}

		if (!_engine->_speechTracing) {
			snprintf(_traceBuffer, sizeof(_traceBuffer), "_%04d%s", index, text);
			memcpy(text, _traceBuffer, strlen(_traceBuffer) + 1);
		}

		uint32 length = strlen(text);
		char *copy = new char[length + 1];

		memcpy(copy, text, length + 1);
		speaker->_entries[index].text = copy;
		speaker->_entries[index].sample = nullptr;

		if (_engine->_speechTracing) {
			Sound *probe = createDefaultSound(_engine, _engine->_audioManager);
			char path[kPathBufferSize];

			snprintf(path, sizeof(path), "%s/speech/%s/%s%04d.mp3", _engine->_gamePath, _engine->_mainplaceName, speaker->_name, speaker->_entryCount);

			if (probe->load(path, 0, 1)) {
				probe->unload();
			}

			delete probe;
			snprintf(_traceBuffer, sizeof(_traceBuffer), "%s: \"%s\"\n", speaker->_name, text);
			_engine->_debugLog->appendToFile(_filePath, _traceBuffer);
		}

		++speaker->_entryCount;
	}

	return 1;
}

SpeechSpeaker *Speech::findSpeaker(const char *speakerName) {
	int i = 0;
	while (i < kMaxSpeakers && _speakers[i]._name[0]) {
		if (scumm_stricmp(speakerName, _speakers[i]._name) == 0) {
			return &_speakers[i];
		}

		++i;
	}

	if (i >= kMaxSpeakers) {
		warning("Speech::findSpeaker(): no free slot for the speaker '%s'", speakerName);

		return nullptr;
	}

	if (strlen(speakerName) >= sizeof(_speakers[i]._name)) {
		warning("Speech::findSpeaker(): the speaker name '%s' is longer than %d characters", speakerName, (int)sizeof(_speakers[i]._name) - 1);
	}

	Common::strlcpy(_speakers[i]._name, speakerName, sizeof(_speakers[i]._name));
	_speakers[i]._entryCount = 0;
	return &_speakers[i];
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

	SpeechEntry *entry = &speaker->_entries[index];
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

		if (!_engine->_audioManager->_systemOpen) {
			(*entries)->sample = nullptr;
		}

		if ((*entries)->sample) {
			(*entries)->sample->playPositioned(0, AudioManager::kClassSpeech, nullptr);
		}
	}

	if (_engine->_speechEnumeration) {
		return text;
	}

	return text + kSpeechPrefixLength;
}

Film::Film() : _decoder(nullptr), _frameImage(nullptr), _escapeWasDown(0) {
}

Film::~Film() {
	delete _decoder;
	_decoder = nullptr;
	delete _frameImage;
	_frameImage = nullptr;
}

Film *Film::open(char *fileName) {
	ZeroComicoEngine *game = g_engine;
	E3d::DisplayBase *displayObject = game->_lucifer->_displayObject;
	if (!displayObject) {
		return nullptr;
	}

	Common::SeekableReadStream *file = openGameStream(fileName);
	if (!file) {
		if (game->_audioManager->_missingFilmName != fileName) {
			warning("Film::open(): the movie '%s' cannot be found", fileName);
			game->_audioManager->_missingFilmName = fileName;
		}

		return nullptr;
	}

	Film *film = new Film();

	film->_decoder = new Video::AVIDecoder();
	film->_decoder->setSoundType(Audio::Mixer::kPlainSoundType);
	if (!film->_decoder->loadStream(file)) {
		warning("Film::open(): the movie '%s' cannot be opened", fileName);
		delete film;

		return nullptr;
	}

	Graphics::PixelFormat format = E3d::DisplayBase::toGraphicsFormat(displayObject->_format);

	film->_decoder->setOutputPixelFormat(format);
	film->_frameImage = new GameImage(game);
	film->_frameImage->_surface = new Graphics::Surface();
	film->_frameImage->_surface->create(film->_decoder->getWidth(), film->_decoder->getHeight(), format);
	film->_frameImage->_width = film->_decoder->getWidth();
	film->_frameImage->_height = film->_decoder->getHeight();
	film->_frameImage->setRect(0, 0, film->_frameImage->_width, film->_frameImage->_height, 1);
	film->_escapeWasDown = game->_keyInput->_keyState[kKeyEscape] & kKeyDownMask;
	film->run();
	return film;
}

int Film::update(Film *film, int loop) {
	ZeroComicoEngine *game = g_engine;
	if (!film || !game->_lucifer->_displayObject) {
		return 0;
	}

	int escapeState = game->_keyInput->_keyState[kKeyEscape] & kKeyDownMask;
	bool escapePressed = escapeState && !film->_escapeWasDown;

	film->_escapeWasDown = escapeState;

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

	film->_frameImage->setRect(0, 0, game->_lucifer->_displayWidth, game->_lucifer->_displayHeight, 0);
	film->_frameImage->blit(0);
	return 1;
}

void Film::close(Film *film) {
	if (film && g_engine->_lucifer->_displayObject) {
		film->stop();
		delete film;
	}
}

int Film::run() {
	_decoder->start();
	return 0;
}

int Film::updateSample() {
	if (_decoder->endOfVideo()) {
		return 1;
	}

	if (_decoder->needsUpdate()) {
		const Graphics::Surface *frame = _decoder->decodeNextFrame();
		Graphics::Surface *target = _frameImage->_surface;
		if (frame && frame->w == target->w && frame->h == target->h) {
			Graphics::crossBlit(static_cast<byte *>(target->getBasePtr(0, 0)), static_cast<const byte *>(frame->getBasePtr(0, 0)), target->pitch, frame->pitch, frame->w, frame->h, target->format, frame->format);
		}
	}

	return 0;
}

int Film::stop() {
	_decoder->stop();
	return 0;
}

int Film::seek(int64 position) {
	if (position == 0) {
		return _decoder->rewind() ? 0 : 1;
	}

	return _decoder->seek(Audio::Timestamp((uint32)(position / kFilmUnitsPerMillisecond), 1000)) ? 0 : 1;
}

int EntityFilm::filmCallback(E3d::SensorSet *sensor, void *other, void *userPointer) {
	AudioManager *audio = g_engine->_audioManager;
	EntityFilm *film = static_cast<EntityFilm *>(userPointer);
	EntityFilm *otherFilm = nullptr;

	if (!film) {
		warning("EntityFilm::filmCallback(): the sensor has no film");

		return 0;
	}

	if (other) {
		otherFilm = static_cast<EntityFilm *>(static_cast<E3d::SensorSet *>(other)->_userPointer);
	}

	if (film->_callback) {
		if (otherFilm) {
			film->_callback(film->_entity, film->_userData, otherFilm->_entity, otherFilm->_userData, sensor->_state);
		} else {
			film->_callback(film->_entity, film->_userData, nullptr, nullptr, sensor->_state);
		}
	}

	int result = audio->_filmCallbackToggle ^ 1;

	audio->_filmCallbackToggle ^= 1;
	return result;
}

void EntityFilm::setEnable(int mode, int enable) {
	if (!mode) {
		if (enable) {
			_sensor->_flags |= 1;
		} else {
			_sensor->_flags &= 0xFFFFFFFE;
		}
	}
}

void EntityFilm::getVector(Vec3 *out) {
	out->_x = _sensor->_hitPoint._x;
	out->_y = _sensor->_hitPoint._y;
	out->_z = _sensor->_hitPoint._z;
}

} // End of namespace ZeroComico

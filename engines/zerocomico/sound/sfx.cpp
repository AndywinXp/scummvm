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

#include "common/archive.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "zerocomico/character.h"
#include "zerocomico/cutscene.h"
#include "zerocomico/e3d/api.h"
#include "zerocomico/jfx_stream.h"
#include "zerocomico/sound/audio_manager.h"
#include "zerocomico/sound/sfx.h"
#include "zerocomico/sound/sound_driver.h"
#include "zerocomico/text_stream.h"
#include "zerocomico/world.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

static const float kDefaultRampSpeed = 1.4285715f;

int Sound::getBus() const {
	if (_stream) {
		return kSoundBusMusic;
	}

	if (_audioClass == AudioManager::kClassSpeech) {
		return kSoundBusSpeech;
	}

	return kSoundBusSfx;
}

float Sound::getClassFactor(const AudioManager *audio) const {
	if (_audioClass < 0) {
		return 1.0f;
	}

	if (_audioClass >= AudioManager::kClassCount) {
		warning("Sound: audio class %d is out of range", _audioClass);

		return 1.0f;
	}

	return (float)((double)audio->_classVolume[_audioClass] / 100.0);
}

int Sound::computeChannelVolume(const AudioManager *audio, float volume) const {
	return (int)(int64)(getClassFactor(audio) * volume * audio->_masterVolume * 255.0f / 10000.0f);
}

Sound::Sound(ZeroComicoEngine *engine) : _channel(-1), _audioClass(-1), _slot(-1), _loop(0), _sample(nullptr), _stream(nullptr), _baseVolume(100.0f), _nearDistance(0.0f),
	_farDistance(engine->metersToUnits(5.0f)), _minVolume(0.0f), _maxVolume(100.0f), _emitter(nullptr), _engine(engine) {
}

Sound::Sound(ZeroComicoEngine *engine, float minimumVolume, float maximumVolume, float nearLimit, float farLimit) : _channel(-1), _audioClass(-1), _slot(-1), _loop(0), _sample(nullptr), _stream(nullptr),
	_baseVolume(100.0f), _nearDistance(nearLimit), _farDistance(farLimit), _minVolume(minimumVolume), _maxVolume(maximumVolume), _emitter(nullptr), _engine(engine) {
}

Common::SeekableReadStream *Sound::openGameStream(const char *path) {
	return SearchMan.createReadStreamForMember(JfxStream::withoutVirtualRoot(Common::Path(path, '/')));
}

void Sound::getListenerPosition(World *world, Vec3 *position, const Vec3 **listener) {
	*listener = position;

	if (world->_currentCameraEntity) {
		world->_currentCameraEntity->getVector(position, 0);
	} else {
		*listener = nullptr;
	}
}

int Sound::isEmpty() {
	return !_sample && !_stream;
}

void Sound::updateVolume() {
	AudioManager *audio = _engine->_audioManager;
	if (audio->_systemOpen && _channel >= 0) {
		if (_sample || _stream) {
			audio->_driver->setVolume(_channel, computeChannelVolume(audio, _baseVolume));
		}
	}
}

void Sound::setVolume(float volume) {
	AudioManager *audio = _engine->_audioManager;
	if (audio->_systemOpen && _channel >= 0) {
		if (_sample || _stream) {
			audio->_driver->setVolume(_channel, computeChannelVolume(audio, volume));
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

			_channel = audio->_driver->playSound(_sample, getBus());
		}

		if (_stream) {
			_channel = audio->_driver->playStream(_stream, getBus());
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

		_channel = audio->_driver->playSoundAttrib(_sample, -1, 0, -1, getBus());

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
		_channel = audio->_driver->playStream(_stream, getBus());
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
	char token[AudioManager::kTokenBufferSize];
	char sampleName[AudioManager::kTokenBufferSize];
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

	Sound::getListenerPosition(world, &position, &listener);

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
	char token[AudioManager::kTokenBufferSize];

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

} // End of namespace ZeroComico

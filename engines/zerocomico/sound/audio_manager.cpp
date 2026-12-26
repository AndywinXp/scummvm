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

#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "zerocomico/e3d/api.h"
#include "zerocomico/sound/audio_manager.h"
#include "zerocomico/sound/sound_driver.h"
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

static const int kCombatCountdown = 560;
static const int kKeyNumPad9 = 73;
static const int kKeyNumPad3 = 81;
static const float kCombatMusicVolume = 60.0f;
static const float kCombatMusicFloor = 5.0f;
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

Sound *AudioManager::createDefaultSound(ZeroComicoEngine *engine, AudioManager *audio) {
	return new Sound(engine, audio->_sampleMinVolume, audio->_sampleMaxVolume, audio->_sampleNearDistance, audio->_sampleFarDistance);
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

	Sound::getListenerPosition(world, &position, &listener);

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

int AudioManager::defaultMusicVolume() const {
	return (int)(int64)_classVolumeDefault[0];
}

} // End of namespace ZeroComico

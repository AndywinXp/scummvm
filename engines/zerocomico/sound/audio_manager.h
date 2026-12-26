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

#ifndef ZEROCOMICO_SOUND_AUDIO_MANAGER_H
#define ZEROCOMICO_SOUND_AUDIO_MANAGER_H

#include "common/scummsys.h"
#include "common/str.h"
#include "common/stream.h"

#include "zerocomico/script_engine.h"
#include "zerocomico/sound/sfx.h"

namespace ZeroComico {

class EnvSoundSet;
class SoundDriver;
class TextStream;
class World;
class ZeroComicoEngine;

class AudioManager {
public:
	enum {
		kSlotCount = 38,
		kClassCount = 8,
		kMaxChannels = 40,
		kPathSize = 1024,
		kPathBufferSize = 2048,
		kTokenBufferSize = 2048,
		kClassMusic = 0,
		kClassSpeech = 1,
		kClassCharacterEvents = 2,
		kClassGameEvents = 3,
		kClassFights = 4,
		kClassEnvSounds = 5,
		kClassObject = 6
	};

	int _musicChangePending;
	char _nextMusicPath[kPathSize];
	char _currentMusicPath[kPathSize];
	char _lastMusicPath[kPathSize];
	float _sampleNearDistance;
	float _sampleFarDistance;
	float _sampleMinVolume;
	float _sampleMaxVolume;
	Sound _music;
	NamedList _samples;
	NamedList _samplesSecond;
	int32 _classSlotCounter[kClassCount];
	float _requestedVolume[kClassCount];
	float _classVolume[kClassCount];
	float _classVolumeStack[kClassCount];
	float _classVolumeDefault[kClassCount];
	Sound *_slots[kSlotCount];
	float _volumeDirtyToken;
	float _masterVolume;
	float _musicRampStep;
	float _musicTargetVolume;
	float _combatSavedVolume;
	SoundDriver *_driver;
	int _systemOpen;
	int32 _loadedSampleCount;
	int _combatCounter;
	EnvSoundSet *_currentEnvSoundSet;
	char _pushedMusicPath[kPathSize];
	float _pushedMusicVolume;
	float _pushedMasterVolume;
	EnvSoundSet *_pushedMusicSet;
	char _combatRestoreMusic[kPathSize];
	float _combatFadeStep;
	int _filmCallbackToggle;
	Common::String _missingFilmName;

	AudioManager(ZeroComicoEngine *engine);
	static Sound *createDefaultSound(ZeroComicoEngine *engine, AudioManager *audio);
	void closeSystem();
	int initSystem(int deviceIndex, int mode);
	Sound *findSample(const char *name, int second);
	int unloadSample(const char *name, int second);
	Sound *loadSample(const char *name, const char *directory, int second);
	void refreshClassVolumes(int slotIndex);
	int saveState(Common::WriteStream *stream);
	int loadState(TextStream *stream);
	void pushClassVolume(int classId, float volume);
	void popClassVolume(int classId);
	int destroyMusic();
	void reset();
	void setMusic(const char *path, float volume, int immediate);
	int nextClassSlot(int classId);
	void stopClassSounds(int classId);
	void update(int immediate);
	void updatePositional(World *world);
	int parseKeyword(TextStream *stream, const char *keyword);
	int findClassId(const char *className);
	void setCombatMusic(int enable);
	int defaultMusicVolume() const;

private:
	ZeroComicoEngine *_engine;
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_SOUND_AUDIO_MANAGER_H

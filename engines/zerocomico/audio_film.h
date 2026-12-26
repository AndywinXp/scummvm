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

#ifndef ZEROCOMICO_AUDIO_FILM_H
#define ZEROCOMICO_AUDIO_FILM_H

#include "common/scummsys.h"
#include "common/str.h"
#include "common/stream.h"

#include "zerocomico/lucifer.h"
#include "zerocomico/script_engine.h"

namespace Video {
class AVIDecoder;
}

namespace ZeroComico {

class Character;
class GameImage;
class Room;
class Sound;
class SoundDriver;
class SoundSample;
class TextStream;
class World;
class ZeroComicoEngine;

class ChSoundEntry {
public:
	char _name[32] = {};
	Character *_character = nullptr;
	Sound *_sample = nullptr;
	int _index = 0;
};

class Sound : public NamedNode {
public:
	int _channel;
	int _audioClass;
	int _slot;
	int _loop;
	SoundSample *_sample;
	SoundSample *_stream;
	float _baseVolume;
	float _nearDistance;
	float _farDistance;
	float _minVolume;
	float _maxVolume;
	Entity *_emitter;

	Sound(ZeroComicoEngine *engine);
	Sound(ZeroComicoEngine *engine, float minimumVolume, float maximumVolume, float nearLimit, float farLimit);
	int isEmpty();
	void updateVolume();
	void setVolume(float volume);
	int load(char *path, int loopFlag, int mode);
	int getLength();
	int getDefaults(int *frequency, int *volume, int *pan, int *priority);
	int getLoop();
	int isPlaying();
	void play(int loopFlag, int slotIndex);
	void playPositioned(int loopFlag, int classId, Entity *emitterEntity);
	void stop();
	void unload();
	void attenuateByDistance(const Vec3 *listener);

private:
	ZeroComicoEngine *_engine;
};

class EnvSoundSet;

class EnvSound : public NamedNode {
public:
	enum {
		kKindIn = 1,
		kKindRun = 2,
		kKindEmitter = 4
	};

	Sound *_sound;
	int _kind;
	int _flag2d;
	int _loop;
	int _enabled;
	int _off;
	float _nearRange;
	float _farRange;
	float _minVolume;
	float _maxVolume;
	float _timeRangeMin;
	float _timeRangeMax;
	int _times;
	float _rampSpeedUp;
	float _rampSpeedDown;
	Entity *_entity;
	Vec3 _pivot;

	EnvSound(ZeroComicoEngine *engine, const char *soundName);
	~EnvSound() override;
	int resolveSample(char *sampleName);
	int parse(World *world, TextStream *stream, const char *inlineText);
	void rampVolume(Sound *target, float volume);
	void setEnabled(int enable);
	void update(const Vec3 *listener, int start);

private:
	ZeroComicoEngine *_engine;
};

class EnvSoundSet {
public:
	enum {
		kMaxChSounds = 16,
		kMusicPathSize = 1024
	};

	Room *_room;
	int _startPending;
	char _musicPath[kMusicPathSize];
	float _musicVolume;
	NamedList _envSounds;
	int32 _chSoundCount;
	ChSoundEntry _chSounds[kMaxChSounds];

	EnvSoundSet();
	void clear();
	void update(World *world);
	EnvSound *findEnvSound(const char *soundName);
	int parseKeyword(Room *owner, World *world, TextStream *stream, const char *keyword);
	int activate();

private:
	ZeroComicoEngine *_engine;
};

class AudioManager {
public:
	enum {
		kSlotCount = 38,
		kClassCount = 8,
		kMaxChannels = 40,
		kPathSize = 1024,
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

private:
	ZeroComicoEngine *_engine;
};

struct SpeechEntry {
	int keep = 0;
	char *text = nullptr;
	Sound *sample = nullptr;
};

class SpeechSpeaker {
public:
	enum {
		kMaxEntries = 1024
	};

	char _name[32];
	int32 _entryCount;
	SpeechEntry *_entries;

	SpeechSpeaker();
	~SpeechSpeaker();
	void clear();
	void unloadSample(int index);
	Sound *loadSample(int index);

private:
	ZeroComicoEngine *_engine;
};

class Speech {
public:
	enum {
		kMaxSpeakers = 32,
		kTraceBufferSize = 4096,
		kFilePathSize = 1024
	};

	SpeechSpeaker _speakers[kMaxSpeakers];
	char _traceBuffer[kTraceBufferSize];
	char _filePath[kFilePathSize];
	int _testSpeaker;
	int _testLine;
	int _testPreviousKey[4];
	int _testModeEnabled;

	Speech(ZeroComicoEngine *owner);
	void freeEntryList(SpeechEntry *entry);
	void updateTestMode();
	int resetSpeakers();
	void clearSpeakers();
	int trace(const char *format, ...);
	int findTextIndex(SpeechSpeaker *speaker, const char *text);
	int registerText(const char *speakerName, char *text);
	SpeechSpeaker *findSpeaker(const char *speakerName);
	Sound *getTextSample(const char *speakerName, const uint8 *text, SpeechEntry **entries, int keep);
	uint8 *playTextSample(const char *speakerName, uint8 *text, SpeechEntry **entries, int play);

private:
	ZeroComicoEngine *_engine;
};

class Film {
public:
	Video::AVIDecoder *_decoder;
	GameImage *_frameImage;
	int _escapeWasDown;

	Film();
	~Film();
	static Film *open(char *fileName);
	static int update(Film *film, int loop);
	static void close(Film *film);
	int run();
	int updateSample();
	int stop();
	int seek(int64 position);
};

class EntityFilm {
public:
	Entity *_entity = nullptr;
	void *_userData = nullptr;
	E3d::SensorSet *_sensor = nullptr;
	EntityFilmCallback _callback = nullptr;

	static int filmCallback(E3d::SensorSet *sensor, void *other, void *userPointer);
	void setEnable(int mode, int enable);
	void getVector(Vec3 *out);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_AUDIO_FILM_H

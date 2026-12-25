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
	char name[32];
	Character *character;
	Sound *sample;
	int index;
};

class Sound : public NamedNode {
public:
	int unk2C;
	int channel;
	int audioClass;
	int slot;
	int loop;
	SoundSample *sample;
	SoundSample *stream;
	float baseVolume;
	float nearDistance;
	float farDistance;
	float minVolume;
	float maxVolume;
	Entity *emitter;

	Sound();
	Sound(float minimumVolume, float maximumVolume, float nearLimit, float farLimit);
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
	void attenuateByDistance(const Vec3 *listener, int unused);
};

class EnvSoundSet;

class EnvSound : public NamedNode {
public:
	enum {
		kKindIn = 1,
		kKindRun = 2,
		kKindEmitter = 4
	};

	Sound *sound;
	int kind;
	int flag2d;
	int loop;
	int enabled;
	int off;
	float nearRange;
	float farRange;
	float minVolume;
	float maxVolume;
	int unk54;
	float timeRangeMin;
	float timeRangeMax;
	int unk60;
	int times;
	int unk68;
	float rampSpeedUp;
	float rampSpeedDown;
	int unk74;
	Entity *entity;
	Vec3 pivot;

	EnvSound(const char *soundName);
	~EnvSound();
	int resolveSample(char *sampleName);
	int parse(World *world, TextStream *stream, const char *inlineText);
	void rampVolume(Sound *target, float volume);
	void setEnabled(int enable);
	void update(const Vec3 *listener, int start);
};

class EnvSoundSet {
public:
	enum {
		kMaxChSounds = 16,
		kMusicPathSize = 1024
	};

	Room *room;
	int startPending;
	char musicPath[kMusicPathSize];
	float musicVolume;
	NamedList envSounds;
	int32 chSoundCount;
	ChSoundEntry chSounds[kMaxChSounds];

	EnvSoundSet();
	void clear();
	void update(World *world);
	EnvSound *findEnvSound(const char *soundName);
	int parseKeyword(Room *owner, World *world, TextStream *stream, const char *keyword);
	int activate();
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

	int musicChangePending;
	char nextMusicPath[kPathSize];
	char currentMusicPath[kPathSize];
	char lastMusicPath[kPathSize];
	float sampleNearDistance;
	float sampleFarDistance;
	float sampleMinVolume;
	float sampleMaxVolume;
	int unkC14;
	int unkC18;
	Sound music;
	NamedList samples;
	NamedList samplesSecond;
	int32 classSlotCounter[kClassCount];
	float requestedVolume[kClassCount];
	float classVolume[kClassCount];
	float classVolumeStack[kClassCount];
	float classVolumeDefault[kClassCount];
	Sound *slots[kSlotCount];
	float volumeDirtyToken;
	float masterVolume;
	float musicRampStep;
	float musicTargetVolume;
	float combatSavedVolume;
	ZeroComicoEngine *engine;
	SoundDriver *driver;
	int systemOpen;
	int32 loadedSampleCount;
	int combatCounter;
	EnvSoundSet *currentEnvSoundSet;
	char pushedMusicPath[kPathSize];
	float pushedMusicVolume;
	float pushedMasterVolume;
	EnvSoundSet *pushedMusicSet;
	char combatRestoreMusic[kPathSize];
	float combatFadeStep;
	int filmCallbackToggle;
	Common::String missingFilmName;

	AudioManager();
	int getDriverCount();
	const char *getDriverName(int index);
	void closeSystem();
	int initSystem(int deviceIndex, int mode, void *window);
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
};

struct SpeechEntry {
	int keep;
	char *text;
	Sound *sample;
};

class SpeechSpeaker {
public:
	enum {
		kMaxEntries = 1024
	};

	char name[32];
	int32 entryCount;
	SpeechEntry *entries;

	SpeechSpeaker();
	~SpeechSpeaker();
	void clear();
	void unloadSample(int index);
	Sound *loadSample(int index);
};

class Speech {
public:
	enum {
		kMaxSpeakers = 32,
		kTraceBufferSize = 4096,
		kFilePathSize = 1024
	};

	ZeroComicoEngine *engine;
	SpeechSpeaker speakers[kMaxSpeakers];
	char traceBuffer[kTraceBufferSize];
	char filePath[kFilePathSize];
	int testSpeaker;
	int testLine;
	int testPreviousKey[4];
	int testModeEnabled;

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
};

class Film {
public:
	Video::AVIDecoder *decoder;
	GameImage *frameImage;
	int escapeWasDown;

	Film();
	~Film();
	static Film *open(char *fileName, void *surface);
	static int update(Film *film, int loop);
	static void close(Film *film);
	int run();
	int updateSample();
	int stop();
	int seek(int64 position);
};

class EntityFilm {
public:
	Entity *entity;
	void *userData;
	E3d::SensorSet *sensor;
	EntityFilmCallback callback;

	static int filmCallback(E3d::SensorSet *sensor, void *other, void *userPointer);
	void setEnable(int mode, int enable);
	void getVector(Vec3 *out);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_AUDIO_FILM_H

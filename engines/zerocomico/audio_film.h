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
#include "common/stream.h"

#include "zerocomico/lucifer.h"
#include "zerocomico/script_engine.h"

namespace Video {
class AVIDecoder;
}

namespace ZeroComico {

class ZeroComicoEngine;
class Room;
class Sound;
class SoundDriver;
class SoundSample;
class TextStream;
class World;

class ChSoundEntry {
public:
	char name[36];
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
	Sound(int, int, int, int);
	int isEmpty();
	void updateVolume(int);
	int setVolume(float);
	int load(char *, int, int);
	int getLength();
	int getDefaults(int, int, int, int);
	int getLoop();
	int isPlaying();
	void play(int, int);
	void playPositioned(int, int, Entity *);
	void stop();
	void unload();
	int attenuateByDistance(void *, int);
};

class EnvSound : public NamedNode {
public:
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

	EnvSound(char *name);
	~EnvSound();
	int resolveSample(char *);
	int parse(int a, int b, const char *text, int inlineFlag);
	void rampVolume(Sound *, float);
	void setEnabled(int);
	int update(void *, int);
};

class EnvSoundSet {
public:
	int unk0;
	int unk4;
	char musicPath[1024];
	float musicVolume;
	NamedList envSounds;
	int32 chSoundCount;
	ChSoundEntry chSounds[16];

	EnvSoundSet();
	void clear();
	void update(World *);
	EnvSound *findEnvSound(const char *);
	int parseKeyword(Room *room, World *world, TextStream *stream, const char *keyword);
	int activate();
};

class AudioManager {
public:
	int musicChangePending;
	char nextMusicPath[1024];
	char currentMusicPath[1024];
	char lastMusicPath[1024];
	float sampleNearDistance;
	float sampleFarDistance;
	float sampleMinVolume;
	float sampleMaxVolume;
	int unkC14;
	int unkC18;
	Sound music;
	NamedList samples;
	NamedList samplesSecond;
	int32 classSlotCounter[8];
	float requestedVolume[8];
	float classVolume[8];
	float classVolumeStack[8];
	float classVolumeDefault[8];
	Sound *slots[38];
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
	char pushedMusicPath[1024];
	float pushedMusicVolume;
	float pushedMasterVolume;
	EnvSoundSet *pushedMusicSet;
	char combatRestoreMusic[1024];
	float combatFadeStep;

	AudioManager();
	int getDriverCount();
	char *getDriverName(int);
	void closeSystem();
	int initSystem(int driver, int mode, void *window);
	Sound *findSample(char *, int);
	int unloadSample(char *, int);
	Sound *loadSample(const char *, const char *, int);
	void refreshClassVolumes(int);
	int saveState(Common::WriteStream *);
	int loadState(void *);
	void pushClassVolume(int, int);
	void popClassVolume(int);
	int destroyMusic();
	void reset();
	void setMusic(char *, float, int);
	int nextClassSlot(int);
	void stopClassSounds(int);
	void update(int);
	void updatePositional(World *);
	int parseKeyword(TextStream *stream, const char *keyword);
	int findClassId(char *);
	void setCombatMusic(int);
};

struct SpeechEntry {
	int unk0;
	char *text;
	Sound *sample;
};

class SpeechSpeaker {
public:
	char name[32];
	int32 entryCount;
	SpeechEntry *entries;

	SpeechSpeaker();
	~SpeechSpeaker();
	uint32 *clear();
	int unloadSample(int);
	Sound *loadSample(int);
};

class Speech {
public:
	ZeroComicoEngine *engine;
	SpeechSpeaker speakers[32];
	char traceBuffer[4096];
	char filePath[1024];
	int testSpeaker;
	int testLine;
	int testPreviousKey[4];

	Speech(ZeroComicoEngine *engine);
	int freeEntryList(SpeechEntry *);
	void updateTestMode();
	int resetSpeakers();
	int clearSpeakers();
	int trace(const char *format, ...);
	int findTextIndex(void *, char *);
	int registerText(char *, char *);
	void *findSpeaker(char *);
	Sound *getTextSample(char *, uint8 *, SpeechEntry **, int);
	uint8 *playTextSample(char *, uint8 *, SpeechEntry **, int);
};

class Film {
public:
	Video::AVIDecoder *decoder;

	Film();
	~Film();
	static Film *open(char *, void *);
	static int update(Film *, int);
	static void close(Film *);
	int run();
	int updateSample();
	int stop();
	int seek(int64);
};

class EntityFilm {
public:
	Entity *entity;
	void *userData;
	E3d::SensorSet *sensor;
	EntityFilmCallback callback;

	static int filmCallback(E3d::SensorSet *sensor, void *other, void *userPointer);
	int setEnable(int, int);
	int getVector(Vec3 *);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_AUDIO_FILM_H

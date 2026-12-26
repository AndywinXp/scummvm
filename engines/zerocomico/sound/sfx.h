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

#ifndef ZEROCOMICO_SOUND_SFX_H
#define ZEROCOMICO_SOUND_SFX_H

#include "common/scummsys.h"
#include "common/stream.h"

#include "zerocomico/lucifer.h"
#include "zerocomico/script_engine.h"

namespace ZeroComico {

class AudioManager;
class Character;
class Room;
class Sound;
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
	static Common::SeekableReadStream *openGameStream(const char *path);
	static void getListenerPosition(World *world, Vec3 *position, const Vec3 **listener);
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

	int getBus() const;
	float getClassFactor(const AudioManager *audio) const;
	int computeChannelVolume(const AudioManager *audio, float volume) const;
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

} // End of namespace ZeroComico

#endif // ZEROCOMICO_SOUND_SFX_H

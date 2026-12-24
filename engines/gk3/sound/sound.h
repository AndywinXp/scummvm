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

#ifndef GK3_SOUND_SOUND_H
#define GK3_SOUND_SOUND_H

#include "common/array.h"
#include "common/list.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"
#include "common/util.h"

#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/sound/sound_resource.h"

namespace Gk3 {

class ClassInfo;
class GConfigFile;
class Notify;
class Persist;
class SoundList;
class SoundResourceWav;
class XAudioDecompresser;

class GSound {
public:
	explicit GSound(int channelType);
	virtual ~GSound();

	virtual void updateVolume();
	virtual bool openSource() = 0;
	virtual void startPlayback() = 0;
	virtual void stopPlayback() = 0;
	virtual void pauseBuffer(int kind) = 0;
	virtual void resumeBuffer(int kind) = 0;
	virtual void onFadeChanged() = 0;
	virtual bool updateStream() = 0;
	virtual void applyVolumeDb(int centibels) = 0;
	virtual void applyPosition(const Vec3 *position) = 0;
	virtual void applyPan(int centibels) = 0;
	virtual void readPlayInfo(int32 *positionMs, uint32 *sample) = 0;
	virtual bool isCompressed() = 0;

	void setVolume(float volume);
	void setPosition(const Vec3 *position);
	void setDistances(float minDistance, float maxDistance);
	void setPositionMode(int mode);
	int computeSoftware3D(int volumeDb, const Vec3 *listenerPos, float yaw, float pitch);
	void refreshVolume();
	bool stepFade(uint32 elapsedMs);
	bool update();
	bool load(const char *name);
	void pause(int kind);
	void resume(int kind);
	void setFading(bool fading);
	void fadeTo(float target, int ms, int mode, const Notify *notify);
	bool isFadingOut() const;
	void stop(bool postNotify);
	void setFinishedNotify(const Notify *notify);
	void setFadeNotify(const Notify *notify);
	void play(const Notify *notify);
	void getPlayInfo(int32 *positionMs, uint32 *sample);
	void postFinishedNotify();
	void postFadeNotify();
	void clearFinishedNotify();
	void clearFadeNotify();

	int getId() const { return _id; }
	const char *getName() const { return _name; }
	int getChannelType() const { return _channelType; }
	uint32 getFlags() const { return _flags; }
	void setFlags(uint32 flags) { _flags = flags; }
	float getVolume() const { return _volume; }
	float getEffectiveVolume() const { return _effectiveVolume; }
	int getPriority() const { return _priority; }
	void setPriority(int priority) { _priority = priority; }
	int getFadeMode() const { return _fadeMode; }

protected:
	int _id;
	char _name[32];
	int _channelType;
	uint32 _flags;
	float _volume;
	float _effectiveVolume;
	float _fadeTarget;
	float _fadeStepPerMs;
	Vec3 _position;
	float _minDistance;
	float _maxDistance;
	int _priority;
	int _fadeMode;
	Notify _finishedNotify;
	Notify _fadeNotify;
};

struct ChannelSettings {
	ChannelSettings() : enabled(false), volume(0.0f) {}

	bool enabled;
	float volume;
};

class GSoundMgr {
public:
	typedef bool (*SoundPredicate)(int soundId, int userData);
	typedef Common::StableMap<int, ChannelSettings> ChannelMap;

	GSoundMgr();
	virtual ~GSoundMgr();

	virtual bool initialize() = 0;
	virtual GSound *createSound(int channelType, const char *name, bool positional) = 0;
	virtual void updateListener() = 0;
	virtual void preload(const char *name, int positional, bool decode) = 0;
	virtual void setSampleRate(int hz);
	virtual void update();
	virtual void shutdown();
	virtual void updateStreams();
	virtual void updateFades(uint32 elapsedMs);
	virtual void updateVoices();
	virtual void setEnabled(bool enabled);
	virtual void setMasterVolume(float volume);
	virtual void setRolloffFactor(float rolloff);
	virtual void setListener(const Vec3 *position, float yaw, float pitch);
	virtual void setMaxVoices(int32 maxVoices);
	virtual void dump();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GSoundMgr *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();

	void appendWavExtension(const char *name, char *out);
	void setChannelEnabled(int channelType, bool enabled);
	void setChannelVolume(int channelType, float volume);
	void stopChannel(int channelType);
	void preloadSound(int channelType, const char *name, int positional, bool decode);
	bool tryInitialize();
	void stopAllSounds(bool postNotify);
	void resumeAllSounds();
	GSound *findSound(int soundId);
	bool soundExists(int soundId);
	int playSound(int channelType, const char *name, float volume, bool loop, int priority, const Notify *notify, bool is3D, const Vec3 *position, float minDistance, float maxDistance);
	int playSound2D(int channelType, const char *name, float volume, bool loop, int priority, const Notify *notify);
	int playSound3D(int channelType, const char *name, float volume, bool loop, int priority, const Vec3 *position, float minDistance, float maxDistance, const Notify *notify);
	void stopSound(int soundId, bool postNotify);
	void fadeSound(int soundId, float volume, int durationMs, int mode, const Notify *notify);
	void pauseSound(int soundId);
	void resumeSound(int soundId);
	void setSoundPosition(int soundId, const Vec3 *position);
	bool isSoundPaused(int soundId);
	float getSoundVolume(int soundId);
	bool isSoundActive(int soundId);
	void getSoundPlayInfo(int soundId, int32 *positionMs, uint32 *sample);
	void setSoundFinishedNotify(int soundId, const Notify *notify);
	int findSoundByName(const char *name);
	int getSoundChannel(int soundId);
	void fadeOutMatching(SoundPredicate predicate, int userData, int fadeMs);
	void pauseMatching(SoundPredicate predicate, int userData);
	void removeMatching(SoundPredicate predicate, int userData, bool postNotify);

	static int amplitudeToCentibels(float amplitudePercent);
	static float centibelsToAmplitude(int centibels);
	static int linearVolumeToCentibels(float volumePercent);
	static float centibelsToLinearVolume(int centibels);
	static float linearVolumeToAmplitude(float volumePercent);
	static float amplitudeToLinearVolume(float amplitudePercent);

	bool isInitialized() const { return _initialized; }
	bool isEnabled() const { return _enabled; }
	bool isChannelEnabled(int channelType);
	const ChannelSettings *findChannel(int channelType) const;
	ChannelMap &getChannelMap() { return _channelMap; }
	int32 getMaxVoices() const { return _maxVoices; }
	float getMasterVolume() const { return _masterVolume; }
	float getSoundRolloff() const { return _soundRolloff; }
	const Vec3 *getListenerPosition() const { return &_listenerPos; }
	float getListenerHeading() const { return _listenerHeading; }
	float getListenerHeadingVertAngle() const { return _listenerHeadingVertAngle; }
	bool getPauseNewSounds() const { return _pauseNewSounds; }
	void setPauseNewSounds(bool pause) { _pauseNewSounds = pause; }
	void setFreeHardware3DBuffers(int32 count);
	bool isPredecodeCompressedSounds() const { return _predecodeCompressedSounds; }
	void setPredecodeCompressedSounds(bool predecode) { _predecodeCompressedSounds = predecode; }
	void setDumpEveryFrame(bool dump) { _dumpEveryFrame = dump; }
	SoundList *getSoundList() const { return _soundList; }
	int getInitAttempts() const { return _initAttempts; }

protected:
	bool _initialized;
	int _initAttempts;
	int _sampleRate;
	float _soundRolloff;
	Vec3 _listenerPos;
	float _listenerHeading;
	float _listenerHeadingVertAngle;
	int32 _maxVoices;
	int32 _freeHardware3DBuffers;
	bool _pauseNewSounds;
	bool _enabled;
	float _masterVolume;
	ChannelMap _channelMap;
	SoundList *_soundList;

private:
	bool _predecodeCompressedSounds;
	bool _dumpEveryFrame;
};

struct SoundPriority {
	bool operator<(const SoundPriority &other) const;

	float key = 0.0f;
	GSound *sound = nullptr;
};

class SoundList {
public:
	SoundList();
	~SoundList();

	void add(GSound *sound);
	void clear();
	void removeAll(bool postNotify);
	void removeChannel(int channelType);
	void updateSoftware3D();
	void updateFades(uint32 elapsedMs);
	void updateStreams();
	void pauseAll(int kind);
	void resumeAll(int kind);
	void refreshVolumes();
	void dump();
	GSound *find(int soundId);
	int findByName(const char *name);
	int32 countHardware3D();
	void remove(GSound *sound, bool postNotify);
	void flushPending(bool silent);
	void fadeOutMatching(GSoundMgr::SoundPredicate predicate, int userData, int fadeMs);
	void pauseMatching(GSoundMgr::SoundPredicate predicate, int userData);
	void removeMatching(GSoundMgr::SoundPredicate predicate, int userData, bool postNotify);
	void updateVoices();

private:
	Common::List<GSound *> _sounds;
	Common::Array<Common::Pair<GSound *, bool> > _pending;
};

class SoundSource {
public:
	SoundSource();
	~SoundSource();

	bool openDecoder();
	const WaveFormat *getFormat() const;
	bool open(const char *name);
	void decodeToMemory();
	bool read(void *buffer, int32 size, int32 *count);
	bool readRaw(int32 position, void *buffer, int32 size, int32 *advance, int32 *count);
	void rewind();
	bool advance(int32 milliseconds);
	bool readDecoded(void *buffer, int32 *count);

	SoundResourceWav *getResource() const { return _resource; }

private:
	SoundSource(const SoundSource &other);
	SoundSource &operator=(const SoundSource &other);

	SoundResourceWav *_resource;
	int32 _rawPosition;
	int32 _bytesRead;
	XAudioDecompresser *_decoder;
};

class SoundSpec {
public:
	static const int kSoundFadeOutDurationMs = 1250;

	SoundSpec();
	explicit SoundSpec(const char *name);
	SoundSpec &operator=(const SoundSpec &other);

	void play(int channelType, const Notify *notify);
	void stop();
	void updatePosition();
	void getPosition(Vec3 *out);

	int getHandle() const { return _handle; }
	void setHandle(int handle) { _handle = handle; }
	const Common::String &getName() const { return _name; }
	void setName(const Common::String &name) { _name = name; }
	float getVolume() const { return _volume; }
	void setVolume(float volume) { _volume = volume; }
	int getRepeat() const { return _repeat; }
	void setRepeat(int repeat) { _repeat = repeat; }
	uint8 getRandom() const { return _random; }
	void setRandom(uint8 random) { _random = random; }
	bool isLoop() const { return _loop; }
	void setLoop(bool loop) { _loop = loop; }
	int getStopMethod() const { return _stopMethod; }
	void setStopMethod(int stopMethod) { _stopMethod = stopMethod; }
	int getFadeInMs() const { return _fadeInMs; }
	void setFadeInMs(int fadeInMs) { _fadeInMs = fadeInMs; }
	int getFadeOutMs() const { return _fadeOutMs; }
	void setFadeOutMs(int fadeOutMs) { _fadeOutMs = fadeOutMs; }
	bool is3D() const { return _is3D; }
	void set3D(bool enabled) { _is3D = enabled; }
	float getMinDist() const { return _minDist; }
	void setMinDist(float minDist) { _minDist = minDist; }
	float getMaxDist() const { return _maxDist; }
	void setMaxDist(float maxDist) { _maxDist = maxDist; }
	const Vec3 *getFixedPosition() const { return &_position; }
	void setFixedPosition(const Vec3 *position) { _position = *position; }
	int getFollowModel() const { return _followModel; }
	void setFollowModel(int followModel) { _followModel = followModel; }

private:
	void setDefaults();

	int _handle;
	Common::String _name;
	float _volume;
	int _repeat;
	uint8 _random;
	bool _loop;
	int _stopMethod;
	int _fadeInMs;
	int _fadeOutMs;
	bool _is3D;
	float _minDist;
	float _maxDist;
	Vec3 _position;
	int _followModel;
};

class SoundThread {
public:
	SoundThread();

	void start();
	void tick(GSoundMgr *soundMgr);

private:
	uint32 _lastFastTick;
	uint32 _lastSlowTick;
	uint32 _slowInterval;
	bool _fastUpdateEnabled;
};

class SoundTrackPauseCookie {
public:
	SoundTrackPauseCookie();
	explicit SoundTrackPauseCookie(int dynamicCtor);
	virtual ~SoundTrackPauseCookie();

	static void *operator new(size_t size);
	static void operator delete(void *block);

	void addTrack(GConfigFile *track);
	const Common::Array<GConfigFile *> &getTracks() const { return _pausedSndTracks; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SoundTrackPauseCookie *object, Persist *persist, int version);
	static SoundTrackPauseCookie *createInstance();
	static ClassInfo *initClassInfo();

private:
	SoundTrackPauseCookie(const SoundTrackPauseCookie &other);
	SoundTrackPauseCookie &operator=(const SoundTrackPauseCookie &other);

	bool persistTracks(Persist *persist, const char *name);

	Common::Array<Common::String> _pausedSndTracksNames;
	Common::Array<GConfigFile *> _pausedSndTracks;
};

class VolumeScope {
public:
	VolumeScope();
	~VolumeScope();

	void set(int channelType, bool enabled, bool stopSounds);

private:
	struct VolumeEntry {
		int channelType = 0;
		bool previousEnabled = false;
	};

	static void restoreVolumeEntry(const VolumeEntry *entry);

	Common::Array<VolumeEntry> _entries;
};

} // End of namespace Gk3

#endif // GK3_SOUND_SOUND_H

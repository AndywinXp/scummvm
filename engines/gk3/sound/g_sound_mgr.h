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

#ifndef GK3_SOUND_G_SOUND_MGR_H
#define GK3_SOUND_G_SOUND_MGR_H

#include "common/scummsys.h"
#include "common/stablemap.h"

#include "gk3/base/vec3.h"

namespace Gk3 {

class ClassInfo;
class GSound;
class Notify;
class Persist;
class SoundList;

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

} // End of namespace Gk3

#endif // GK3_SOUND_G_SOUND_MGR_H

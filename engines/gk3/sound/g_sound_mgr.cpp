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

#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/persist/persist.h"
#include "gk3/sound/g_sound.h"
#include "gk3/sound/g_sound_mgr.h"
#include "gk3/sound/sound_list.h"
#include "gk3/sound/sound_resource.h"

namespace Gk3 {

static const uint32 kSoundNameBufferSize = 260;

GSoundMgr::GSoundMgr() : _initialized(false), _initAttempts(0), _sampleRate(44100), _soundRolloff(3.0f), _listenerPos(Vec3::zero), _listenerHeading(0.0f), _listenerHeadingVertAngle(0.0f), _maxVoices(16), _freeHardware3DBuffers(0), _pauseNewSounds(false), _enabled(true), _masterVolume(100.0f), _soundList(nullptr), _predecodeCompressedSounds(false), _dumpEveryFrame(false) {
	_soundList = new SoundList();

	ChannelSettings &channel = _channelMap[0];

	channel.enabled = true;
	channel.volume = 100.0f;
	SoundResource::initCache();
}

GSoundMgr::~GSoundMgr() {
	delete _soundList;
}

void GSoundMgr::serializeFields(Persist *persist, int version) {
	const float defaultZeroFloat = 0.0f;

	Persist::persistValue(persist, "soundRolloff", &_soundRolloff, &defaultZeroFloat);
	Persist::persistVec3(persist, "listenerPos", &_listenerPos, &Vec3::zero);
	Persist::persistValue(persist, "listenerHeading", &_listenerHeading, &defaultZeroFloat);
	Persist::persistValue(persist, "listenerHeadingVertAngle", &_listenerHeadingVertAngle, &defaultZeroFloat);

	if (!persist->isSaving())
		setListener(&_listenerPos, _listenerHeading, _listenerHeadingVertAngle);
}

void GSoundMgr::serializeFieldsCallback(GSoundMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GSoundMgr::appendWavExtension(const char *name, char *out) {
	if (strlen(name) >= kSoundNameBufferSize)
		warning("GSoundMgr::appendWavExtension(): the sound name '%s' is too long and is truncated", name);

	Common::strlcpy(out, name, kSoundNameBufferSize);

	if (!strchr(out, '.'))
		Common::strlcat(out, ".wav", kSoundNameBufferSize);
}

void GSoundMgr::shutdown() {
	stopAllSounds(false);
	_enabled = false;
	_soundList->flushPending(true);
	SoundResource::shutdownCache();
}

void GSoundMgr::setEnabled(bool enabled) {
	if (!_enabled || enabled) {
		if (!_enabled && enabled)
			tryInitialize();
	} else {
		stopAllSounds(true);
	}

	_enabled = enabled;
}

void GSoundMgr::setChannelEnabled(int channelType, bool enabled) {
	ChannelSettings &channel = _channelMap[channelType];
	if (channel.enabled != enabled) {
		channel.enabled = enabled;
		if (!enabled)
			stopChannel(channelType);
	}
}

void GSoundMgr::setChannelVolume(int channelType, float volume) {
	ChannelSettings &channel = _channelMap[channelType];
	if (channel.volume != volume) {
		channel.volume = volume;
		_soundList->refreshVolumes();
	}
}

void GSoundMgr::stopChannel(int channelType) {
	_soundList->removeChannel(channelType);
}

void GSoundMgr::preloadSound(int channelType, const char *name, int positional, bool decode) {
	if (!_enabled)
		return;

	const ChannelSettings *channel = findChannel(channelType);
	if (!channel) {
		warning("GSoundMgr::preloadSound(): channel %d does not exist", channelType);
		return;
	}

	if (channel->enabled) {
		char fullName[kSoundNameBufferSize];

		appendWavExtension(name, fullName);
		preload(fullName, positional, decode);
	}
}

void GSoundMgr::setMaxVoices(int32 maxVoices) {
	_maxVoices = maxVoices;
}

void GSoundMgr::setRolloffFactor(float rolloff) {
	_soundRolloff = rolloff;
}

void GSoundMgr::setListener(const Vec3 *position, float yaw, float pitch) {
	_listenerPos = *position;
	_listenerHeading = yaw;
	_listenerHeadingVertAngle = pitch;
	_soundList->updateSoftware3D();
}

void GSoundMgr::dump() {
	_soundList->dump();
}

void GSoundMgr::setSampleRate(int hz) {
	if (hz == 44100)
		_sampleRate = 44100;
	else if (hz == 11025)
		_sampleRate = 11025;
	else
		_sampleRate = 22050;
}

bool GSoundMgr::tryInitialize() {
	if (!_initialized) {
		if (_initAttempts >= 25) {
			if (_initAttempts == 25) {
				_initAttempts = 26;
				g_engine->errorBox("Sound system failed to initialize after multiple attempts, sound disabled.");
			}
		} else {
			_initAttempts++;
			_initialized = initialize();
			if (_initialized) {
				setRolloffFactor(_soundRolloff);
				setListener(&_listenerPos, _listenerHeading, _listenerHeadingVertAngle);
			}
		}
	}

	return _initialized;
}

void GSoundMgr::update() {
	if (!_initialized)
		return;

	if (_dumpEveryFrame && Gk3Engine::getExecutableMode() == kExecutableModeRelease)
		dump();

	updateListener();
	_soundList->flushPending(false);
}

void GSoundMgr::updateVoices() {
	_soundList->updateVoices();
}

void GSoundMgr::updateFades(uint32 elapsedMs) {
	_soundList->updateFades(elapsedMs);
}

void GSoundMgr::updateStreams() {
	_soundList->updateStreams();
}

void GSoundMgr::setMasterVolume(float volume) {
	_masterVolume = volume;
	_soundList->refreshVolumes();
}

void GSoundMgr::stopAllSounds(bool postNotify) {
	_soundList->removeAll(postNotify);
	_soundList->clear();
}

void GSoundMgr::resumeAllSounds() {
	_soundList->resumeAll(16);
}

GSound *GSoundMgr::findSound(int soundId) {
	return _soundList->find(soundId);
}

bool GSoundMgr::soundExists(int soundId) {
	return findSound(soundId) != nullptr;
}

int GSoundMgr::playSound(int channelType, const char *name, float volume, bool loop, int priority, const Notify *notify, bool is3D, const Vec3 *position, float minDistance, float maxDistance) {
	bool channelEnabled = false;

	if (_enabled) {
		const ChannelSettings *channel = findChannel(channelType);
		if (channel)
			channelEnabled = channel->enabled;
		else
			warning("GSoundMgr::playSound(): channel %d does not exist", channelType);
	}

	if (_enabled && channelEnabled && (_initialized || tryInitialize())) {
		float amplitude = linearVolumeToAmplitude(volume);
		char fullName[kSoundNameBufferSize];

		appendWavExtension(name, fullName);

		GSound *sound = createSound(channelType, fullName, is3D);
		if (sound) {
			if (loop)
				sound->setFlags(sound->getFlags() | 1);
			else
				sound->setFlags(sound->getFlags() & ~1u);

			sound->setPriority(priority);
			sound->setVolume(0.0f);

			if (is3D) {
				sound->setPosition(position);
				sound->setDistances(minDistance, maxDistance);
			}

			sound->play(notify);
			sound->setVolume(amplitude);

			if ((sound->getFlags() & 4) != 0)
				sound->refreshVolume();

			_soundList->add(sound);
			return sound->getId();
		}
	}

	if (notify)
		g_engine->postNotify(notify);

	return 0;
}

int GSoundMgr::playSound2D(int channelType, const char *name, float volume, bool loop, int priority, const Notify *notify) {
	return playSound(channelType, name, volume, loop, priority, notify, false, &Vec3::zero, 0.0f, 0.0f);
}

int GSoundMgr::playSound3D(int channelType, const char *name, float volume, bool loop, int priority, const Vec3 *position, float minDistance, float maxDistance, const Notify *notify) {
	return playSound(channelType, name, volume, loop, priority, notify, true, position, minDistance, maxDistance);
}

void GSoundMgr::stopSound(int soundId, bool postNotify) {
	GSound *sound = findSound(soundId);
	if (sound) {
		sound->stop(postNotify);
		_soundList->remove(sound, postNotify);
	}
}

void GSoundMgr::fadeSound(int soundId, float volume, int durationMs, int mode, const Notify *notify) {
	GSound *sound = findSound(soundId);
	if (sound)
		sound->fadeTo(linearVolumeToAmplitude(volume), durationMs, mode, notify);
}

void GSoundMgr::pauseSound(int soundId) {
	GSound *sound = findSound(soundId);
	if (sound)
		sound->pause(16);
}

void GSoundMgr::resumeSound(int soundId) {
	GSound *sound = findSound(soundId);
	if (sound)
		sound->resume(16);
}

void GSoundMgr::setSoundPosition(int soundId, const Vec3 *position) {
	GSound *sound = findSound(soundId);
	if (sound)
		sound->setPosition(position);
}

bool GSoundMgr::isSoundPaused(int soundId) {
	GSound *sound = findSound(soundId);
	if (sound)
		return (sound->getFlags() & 0x10) != 0;

	return false;
}

float GSoundMgr::getSoundVolume(int soundId) {
	GSound *sound = findSound(soundId);
	if (sound)
		return amplitudeToLinearVolume(sound->getVolume());

	return 0.0f;
}

bool GSoundMgr::isSoundActive(int soundId) {
	GSound *sound = findSound(soundId);
	if (!sound)
		return false;

	uint32 flags = sound->getFlags();
	return ((flags & 8) == 0 || sound->getFadeMode() != 1) && (flags & 0x100) == 0;
}

void GSoundMgr::getSoundPlayInfo(int soundId, int32 *positionMs, uint32 *sample) {
	*positionMs = 0;
	*sample = 0;

	GSound *sound = findSound(soundId);
	if (sound)
		sound->getPlayInfo(positionMs, sample);
}

void GSoundMgr::setSoundFinishedNotify(int soundId, const Notify *notify) {
	GSound *sound = findSound(soundId);
	if (sound) {
		sound->clearFinishedNotify();
		sound->setFinishedNotify(notify);
	}
}

int GSoundMgr::findSoundByName(const char *name) {
	char fullName[kSoundNameBufferSize];

	appendWavExtension(name, fullName);
	return _soundList->findByName(fullName);
}

int GSoundMgr::getSoundChannel(int soundId) {
	GSound *sound = findSound(soundId);
	if (sound)
		return sound->getChannelType();

	return -1;
}

void GSoundMgr::fadeOutMatching(SoundPredicate predicate, int userData, int fadeMs) {
	_soundList->fadeOutMatching(predicate, userData, fadeMs);
}

void GSoundMgr::pauseMatching(SoundPredicate predicate, int userData) {
	_soundList->pauseMatching(predicate, userData);
}

void GSoundMgr::removeMatching(SoundPredicate predicate, int userData, bool postNotify) {
	_soundList->removeMatching(predicate, userData, postNotify);
}

int GSoundMgr::amplitudeToCentibels(float amplitudePercent) {
	if (amplitudePercent <= 100.0) {
		if (amplitudePercent >= 1.0)
			return (int)(int64)(log10((double)amplitudePercent * (double)0.01f) * 20.0 * 100.0 + 0.5);

		return -10000;
	}

	return 0;
}

float GSoundMgr::centibelsToAmplitude(int centibels) {
	if (centibels)
		return (float)(pow(10.0, (double)centibels * 0.0005) * 100.0);

	return 100.0f;
}

int GSoundMgr::linearVolumeToCentibels(float volumePercent) {
	double volume = volumePercent;

	if (volumePercent <= 100.0) {
		if (volume < 0.0)
			volume = 0.0;

		if (volume <= 0.0)
			return -10000;
	} else {
		volume = 100.0;
	}

	return (int)(int64)(0.5 - (100.0 - volume) * 40.0);
}

float GSoundMgr::centibelsToLinearVolume(int centibels) {
	if (centibels <= 0) {
		if (centibels < -10000)
			centibels = -10000;
	} else {
		centibels = 0;
	}

	return (float)((double)(centibels + 4000) * (double)0.025f);
}

float GSoundMgr::linearVolumeToAmplitude(float volumePercent) {
	return centibelsToAmplitude(linearVolumeToCentibels(volumePercent));
}

float GSoundMgr::amplitudeToLinearVolume(float amplitudePercent) {
	return centibelsToLinearVolume(amplitudeToCentibels(amplitudePercent));
}

bool GSoundMgr::isChannelEnabled(int channelType) {
	const ChannelSettings *channel = findChannel(channelType);
	if (!channel) {
		warning("GSoundMgr::isChannelEnabled(): channel %d does not exist", channelType);
		return false;
	}

	return channel->enabled;
}

const ChannelSettings *GSoundMgr::findChannel(int channelType) const {
	ChannelMap::const_iterator channel = _channelMap.find(channelType);
	if (channel == _channelMap.end())
		return nullptr;

	return &channel->second;
}

void GSoundMgr::setFreeHardware3DBuffers(int32 count) {
	if (count > 0)
		warning("GSoundMgr::setFreeHardware3DBuffers(): hardware 3D buffers are not available, positional sounds use the software volume and pan");

	_freeHardware3DBuffers = count;
}

} // End of namespace Gk3

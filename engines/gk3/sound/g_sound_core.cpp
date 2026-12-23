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

#include "common/debug.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/base/vector3.h"
#include "gk3/config/g_config_file.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/sound/g_sound.h"
#include "gk3/sound/g_sound_mgr.h"
#include "gk3/sound/sound_list.h"
#include "gk3/sound/sound_resource.h"
#include "gk3/sound/sound_spec.h"
#include "gk3/sound/sound_thread.h"
#include "gk3/sound/sound_track_pause_cookie.h"
#include "gk3/sound/volume_scope.h"

namespace Gk3 {

static const uint32 kSoundNameBufferSize = 260;

GSound::GSound(int channelType) : _channelType(channelType), _flags(0), _volume(100.0f), _effectiveVolume(100.0f), _fadeTarget(0.0f), _fadeStepPerMs(0.0f), _position(Vec3::zero), _minDistance(0.0f), _maxDistance(0.0f), _priority(0), _fadeMode(0) {
	_id = g_engine->nextSoundId();
	_name[0] = 0;
	clearFinishedNotify();
	clearFadeNotify();
}

GSound::~GSound() {
}

void GSound::updateVolume() {
	GSoundMgr *soundMgr = g_engine->getSoundMgr();
	int soundDb = GSoundMgr::amplitudeToCentibels(_volume);
	const ChannelSettings *channel = soundMgr->findChannel(_channelType);
	float channelVolume = 100.0f;

	if (channel)
		channelVolume = channel->volume;
	else
		warning("GSound::updateVolume(): channel %d does not exist", _channelType);

	int channelDb = GSoundMgr::amplitudeToCentibels(channelVolume);
	int totalDb = channelDb + GSoundMgr::amplitudeToCentibels(soundMgr->getMasterVolume()) + soundDb;

	if (_flags & 4)
		totalDb = computeSoftware3D(totalDb, soundMgr->getListenerPosition(), soundMgr->getListenerHeading(), soundMgr->getListenerHeadingVertAngle());

	if (totalDb <= 0) {
		if (totalDb < -10000)
			totalDb = -10000;
	} else {
		totalDb = 0;
	}

	applyVolumeDb(totalDb);
	_effectiveVolume = GSoundMgr::centibelsToAmplitude(totalDb);
}

void GSound::setVolume(float volume) {
	_volume = volume;
	updateVolume();
}

void GSound::setPosition(const Vec3 *position) {
	_position = *position;
	applyPosition(&_position);
}

void GSound::setDistances(float minDistance, float maxDistance) {
	_minDistance = minDistance;
	_maxDistance = maxDistance;
}

void GSound::setPositionMode(int mode) {
	if (mode == 2)
		_flags = (_flags & 0xFFFFFFF9) | 4;
	else if (mode == 1)
		_flags = (_flags & 0xFFFFFFF9) | 2;
	else
		_flags &= 0xFFFFFFF9;
}

int GSound::computeSoftware3D(int volumeDb, const Vec3 *listenerPos, float yaw, float pitch) {
	int result = volumeDb;
	Vector3 source(_position.x, _position.y, _position.z);
	Vector3 listener(listenerPos->x, listenerPos->y, listenerPos->z);
	double distance = source.distanceTo(&listener.x);
	if (distance >= _maxDistance)
		return -10000;

	if (distance > _minDistance) {
		double scaled = (distance - _minDistance) / _minDistance * -600.0 - 0.5;
		int64 truncated = 0;

		if (scaled > -9.2e18 && scaled < 9.2e18)
			truncated = (int64)scaled;
		else
			warning("GSound::computeSoftware3D(): the attenuation %f of '%s' is out of range", scaled, _name);

		int attenuation = (int32)truncated;
		if (attenuation < -10000)
			attenuation = -10000;

		if (attenuation >= 0)
			attenuation = 0;

		result = attenuation + volumeDb;
	}

	float heading = listener.headingTo(&source.x);
	float difference = Gk3Engine::angleDifference(heading, yaw + 1.5707964f);
	double angle = difference;
	if (angle < 0.0)
		angle = -angle;

	double frontness = ((double)3.1415927f - angle) * (double)31.830988f;
	float otherSide = (float)(100.0 - frontness);
	int panDb;

	if (frontness < otherSide) {
		result = GSoundMgr::amplitudeToCentibels(otherSide) + result;

		float doubled = (float)frontness;
		doubled = doubled + doubled;
		panDb = GSoundMgr::amplitudeToCentibels(doubled);
	} else {
		float adjusted = (float)frontness;

		result = GSoundMgr::amplitudeToCentibels(adjusted) + result;

		float doubled = otherSide + otherSide;
		panDb = -GSoundMgr::amplitudeToCentibels(doubled);
	}

	applyPan(panDb);
	return result;
}

void GSound::refreshVolume() {
	updateVolume();
	_flags &= ~0x40u;
}

bool GSound::stepFade(uint32 elapsedMs) {
	if (!(_flags & 8))
		return false;

	double target = (double)elapsedMs * _fadeStepPerMs + _volume;

	if (_fadeStepPerMs <= 0.0f) {
		if (target < _fadeTarget)
			target = _fadeTarget;
	} else if (target > _fadeTarget) {
		target = _fadeTarget;
	}

	if (target != _volume)
		setVolume((float)target);

	if (_volume != _fadeTarget)
		return false;

	setFadeNotify(nullptr);
	setFading(false);

	if (_fadeMode == 2)
		pause(16);

	return _fadeMode == 1;
}

bool GSound::update() {
	return updateStream();
}

bool GSound::load(const char *name) {
	if (!g_engine->getSoundMgr())
		return false;

	if (strlen(name) >= sizeof(_name))
		warning("GSound::load(): the sound name '%s' is too long and is truncated", name);

	Common::strlcpy(_name, name, sizeof(_name));
	return openSource();
}

void GSound::pause(int kind) {
	uint32 bit = kind != 32 ? 16 : 32;

	if ((_flags & bit) == 0) {
		if ((_flags & 0x20) != 0 && kind == 16)
			resume(32);

		pauseBuffer(kind);
		_flags |= bit;
	}
}

void GSound::resume(int kind) {
	uint32 bit = kind != 32 ? 16 : 32;

	if ((_flags & bit) != 0) {
		_flags &= ~bit;
		resumeBuffer(kind);
	}
}

void GSound::setFading(bool fading) {
	if (fading)
		_flags |= 8;
	else
		_flags &= ~8u;

	onFadeChanged();
}

void GSound::fadeTo(float target, int ms, int mode, const Notify *notify) {
	setFadeNotify(notify);

	if (!isFadingOut()) {
		if (ms <= 0)
			ms = 1;

		double difference = (double)target - (double)_volume;

		_fadeTarget = target;
		_fadeMode = mode;
		_fadeStepPerMs = (float)(difference / (double)ms);
		setFading(true);
	}
}

bool GSound::isFadingOut() const {
	if ((_flags & 8) == 0)
		return false;

	return _fadeMode == 1;
}

void GSound::stop(bool postNotify) {
	if (!postNotify) {
		clearFinishedNotify();
		clearFadeNotify();
	}

	setFadeNotify(nullptr);
	setFinishedNotify(nullptr);
	stopPlayback();
	_flags &= ~0x80u;
}

void GSound::setFinishedNotify(const Notify *notify) {
	postFinishedNotify();

	if (notify) {
		_finishedNotify.setTarget(notify->getTarget());
		_finishedNotify.setCode(notify->getCode());
	}
}

void GSound::setFadeNotify(const Notify *notify) {
	postFadeNotify();

	if (notify) {
		_fadeNotify.setTarget(notify->getTarget());
		_fadeNotify.setCode(notify->getCode());
	}
}

void GSound::play(const Notify *notify) {
	setFinishedNotify(notify);

	if (g_engine->getSoundMgr()->getPauseNewSounds())
		pause(16);
	else
		startPlayback();

	_flags |= 0x80;
}

void GSound::getPlayInfo(int32 *positionMs, uint32 *sample) {
	readPlayInfo(positionMs, sample);
}

void GSound::postFinishedNotify() {
	g_engine->postNotify(&_finishedNotify);
	clearFinishedNotify();
}

void GSound::postFadeNotify() {
	g_engine->postNotify(&_fadeNotify);
	clearFadeNotify();
}

void GSound::clearFinishedNotify() {
	_finishedNotify.setTarget(0);
	_finishedNotify.setCode(0);
}

void GSound::clearFadeNotify() {
	_fadeNotify.setTarget(0);
	_fadeNotify.setCode(0);
}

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

ClassInfo *GSoundMgr::initClassInfo() {
	return new ClassInfo("GSoundMgr", 1, 76, 50, nullptr, reinterpret_cast<PersistCallbackFunction>(&GSoundMgr::serializeFieldsCallback), nullptr, 0, nullptr);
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

bool SoundPriority::operator<(const SoundPriority &other) const {
	if (key == other.key) {
		uint32 ownFlags = sound->getFlags();
		uint32 otherFlags = other.sound->getFlags();

		if ((ownFlags & 0x20) != 0 && (otherFlags & 0x20) == 0)
			return true;

		if ((ownFlags & 0x20) == 0 && (otherFlags & 0x20) != 0)
			return false;

		return (signed char)sound->getName()[0] < (signed char)other.sound->getName()[0];
	}

	return key < (double)other.key;
}

SoundList::SoundList() {
}

SoundList::~SoundList() {
	_sounds.clear();
	_pending.clear();
}

void SoundList::add(GSound *sound) {
	_sounds.push_back(sound);
}

void SoundList::clear() {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it)
		delete *it;

	_sounds.clear();
}

void SoundList::removeAll(bool postNotify) {
	Common::Array<GSound *> collected;

	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it)
		collected.push_back(*it);

	for (uint i = 0; i < collected.size(); i++)
		remove(collected[i], postNotify);
}

void SoundList::removeChannel(int channelType) {
	Common::Array<GSound *> collected;

	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if ((*it)->getChannelType() == channelType)
			collected.push_back(*it);
	}

	for (uint i = 0; i < collected.size(); i++)
		remove(collected[i], true);
}

void SoundList::updateSoftware3D() {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if (((*it)->getFlags() & 0x44) != 0)
			(*it)->refreshVolume();
	}
}

void SoundList::updateFades(uint32 elapsedMs) {
	Common::Array<GSound *> collected;

	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		bool finished = false;

		if (((*it)->getFlags() & 8) != 0)
			finished = (*it)->stepFade(elapsedMs);

		if (finished)
			collected.push_back(*it);
	}

	for (uint i = 0; i < collected.size(); i++)
		remove(collected[i], true);
}

void SoundList::updateStreams() {
	Common::Array<GSound *> collected;

	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if ((*it)->update())
			collected.push_back(*it);
	}

	for (uint i = 0; i < collected.size(); i++)
		remove(collected[i], true);
}

void SoundList::pauseAll(int kind) {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it)
		(*it)->pause(kind);
}

void SoundList::resumeAll(int kind) {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it)
		(*it)->resume(kind);
}

void SoundList::refreshVolumes() {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it)
		(*it)->setVolume((*it)->getVolume());
}

void SoundList::dump() {
	debug("GSoundMgr::Dump: %d active sounds", (int)_sounds.size());

	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it)
		debug("%s", (*it)->getName());
}

GSound *SoundList::find(int soundId) {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if ((*it)->getId() == soundId)
			return *it;
	}

	return nullptr;
}

int SoundList::findByName(const char *name) {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if (!scumm_stricmp((*it)->getName(), name))
			return (*it)->getId();
	}

	return 0;
}

int32 SoundList::countHardware3D() {
	int32 count = 0;

	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if (((*it)->getFlags() & 2) != 0)
			count++;
	}

	return count;
}

void SoundList::remove(GSound *sound, bool postNotify) {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if (*it != sound)
			continue;

		_sounds.erase(it);

		for (uint i = 0; i < _pending.size(); i++) {
			if (_pending[i].first == sound)
				return;
		}

		_pending.push_back(Common::Pair<GSound *, bool>(sound, postNotify));
		return;
	}
}

void SoundList::flushPending(bool silent) {
	for (uint i = 0; i < _pending.size(); i++) {
		GSound *sound = _pending[i].first;
		bool postNotify = silent ? false : _pending[i].second;

		sound->stop(postNotify);
		delete sound;
	}

	_pending.clear();
}

void SoundList::fadeOutMatching(GSoundMgr::SoundPredicate predicate, int userData, int fadeMs) {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if (predicate((*it)->getId(), userData))
			(*it)->fadeTo(0.0f, fadeMs, 1, nullptr);
	}
}

void SoundList::pauseMatching(GSoundMgr::SoundPredicate predicate, int userData) {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if (predicate((*it)->getId(), userData))
			(*it)->pause(16);
	}
}

void SoundList::removeMatching(GSoundMgr::SoundPredicate predicate, int userData, bool postNotify) {
	Common::Array<GSound *> collected;

	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if (predicate((*it)->getId(), userData))
			collected.push_back(*it);
	}

	for (uint i = 0; i < collected.size(); i++)
		remove(collected[i], postNotify);
}

void SoundList::updateVoices() {
	Common::Array<GSound *> inaudible;
	Common::Array<SoundPriority> candidates;

	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		GSound *sound = *it;
		uint32 flags = sound->getFlags();
		if ((flags & 0x10) != 0)
			continue;

		float effectiveVolume = sound->getEffectiveVolume();
		if (fabs((double)effectiveVolume - (double)0.1f) >= 0.0000009999999974752427) {
			float priority = (float)sound->getPriority();
			if (sound->isCompressed() && priority < 80.0f) {
				float key = priority;

				if ((flags & 2) != 0)
					key = (float)((double)priority - ((double)sound->getVolume() - (double)effectiveVolume));

				SoundPriority entry;

				entry.key = key;
				entry.sound = sound;
				candidates.push_back(entry);
			}
		} else {
			inaudible.push_back(sound);
		}
	}

	for (uint i = 1; i < candidates.size(); i++) {
		SoundPriority item = candidates[i];
		uint position = i;
		while (position > 0 && item < candidates[position - 1]) {
			candidates[position] = candidates[position - 1];
			position--;
		}

		candidates[position] = item;
	}

	for (uint i = 0; i < inaudible.size(); i++) {
		if ((inaudible[i]->getFlags() & 0x20) == 0)
			inaudible[i]->pause(32);
	}

	int32 remaining = (int32)candidates.size();
	int32 maxVoices = g_engine->getSoundMgr()->getMaxVoices();

	for (uint i = 0; i < candidates.size(); i++) {
		GSound *sound = candidates[i].sound;

		if (remaining <= maxVoices) {
			if ((sound->getFlags() & 0x20) != 0)
				sound->resume(32);
		} else {
			remaining--;

			if ((sound->getFlags() & 0x20) == 0)
				sound->pause(32);
		}
	}
}

SoundThread::SoundThread() : _lastFastTick(0), _lastSlowTick(0), _slowInterval(1), _fastUpdateEnabled(true) {
}

void SoundThread::start() {
	uint32 now = g_engine->getSystemTime();

	_lastFastTick = now;
	_lastSlowTick = now;
}

void SoundThread::tick(GSoundMgr *soundMgr) {
	uint32 now = g_engine->getSystemTime();
	uint32 fastElapsed = now - _lastFastTick;
	if (fastElapsed >= 50) {
		_lastFastTick = now;
		soundMgr->updateVoices();

		if (_fastUpdateEnabled)
			soundMgr->updateFades(fastElapsed);
	}

	uint32 slowElapsed = now - _lastSlowTick;
	if (slowElapsed >= _slowInterval) {
		_lastSlowTick = now;
		soundMgr->updateStreams();
	}
}

VolumeScope::VolumeScope() {
}

VolumeScope::~VolumeScope() {
	for (uint i = 0; i < _entries.size(); i++)
		restoreVolumeEntry(&_entries[i]);
}

void VolumeScope::restoreVolumeEntry(const VolumeEntry *entry) {
	g_engine->setChannelEnabled(entry->channelType, entry->previousEnabled);
}

void VolumeScope::set(int channelType, bool enabled, bool stopSounds) {
	bool previousEnabled = g_engine->isChannelEnabled(channelType);
	if (previousEnabled != enabled) {
		VolumeEntry entry;

		entry.channelType = channelType;
		entry.previousEnabled = previousEnabled;
		_entries.push_back(entry);
		g_engine->setChannelEnabled(channelType, enabled);
	}

	if (stopSounds) {
		if (channelType == 16)
			g_engine->getSoundMgr()->stopAllSounds(true);
		else
			g_engine->getSoundMgr()->stopChannel(channelType);
	}
}

SoundSpec::SoundSpec() : _followModel(0) {
	setDefaults();
}

SoundSpec::SoundSpec(const char *name) : _followModel(0) {
	setDefaults();

	if (name)
		_name = name;
}

void SoundSpec::setDefaults() {
	_handle = 0;
	_volume = 100.0f;
	_repeat = 0;
	_random = 100;
	_loop = false;
	_stopMethod = 0;
	_fadeInMs = 0;
	_fadeOutMs = 0;
	_is3D = false;
	_minDist = 60.0f;
	_maxDist = 840.0f;
	_position = Vec3::zero;
}

SoundSpec &SoundSpec::operator=(const SoundSpec &other) {
	_handle = other._handle;
	_name = other._name;
	_volume = other._volume;
	_repeat = other._repeat;
	_random = other._random;
	_loop = other._loop;
	_stopMethod = other._stopMethod;
	_fadeInMs = other._fadeInMs;
	_fadeOutMs = other._fadeOutMs;
	_is3D = other._is3D;
	_minDist = other._minDist;
	_maxDist = other._maxDist;
	_position = other._position;
	_followModel = other._followModel;
	return *this;
}

void SoundSpec::play(int channelType, const Notify *notify) {
	GSoundMgr *soundMgr = g_engine->getSoundMgr();
	float volume = _fadeInMs <= 0 ? _volume : 0.0f;
	const Notify *passed = notify && notify->getTarget() != 0 ? notify : nullptr;

	if (_handle == 0 || !soundMgr->soundExists(_handle)) {
		int priority = 10 * channelType;
		int handle;

		if (!_is3D) {
			handle = soundMgr->playSound2D(channelType, _name.c_str(), volume, _loop, priority, passed);
		} else {
			Vec3 position;

			if (_followModel)
				getPosition(&position);
			else
				position = _position;

			handle = soundMgr->playSound3D(channelType, _name.c_str(), volume, _loop, priority, &position, _minDist, _maxDist, passed);
		}

		_handle = handle;

		if (_fadeInMs > 0 && handle)
			soundMgr->fadeSound(handle, _volume, _fadeInMs, 0, nullptr);
	} else {
		soundMgr->setSoundFinishedNotify(_handle, passed);
		soundMgr->resumeSound(_handle);

		double soundVolume = soundMgr->getSoundVolume(_handle);
		if (fabs(soundVolume - _volume) >= 0.0000009999999974752427)
			soundMgr->fadeSound(_handle, _volume, kSoundFadeOutDurationMs, 0, nullptr);
	}
}

void SoundSpec::stop() {
	GSoundMgr *soundMgr = g_engine->getSoundMgr();

	if (_stopMethod == 1) {
		if (_fadeOutMs > 0) {
			soundMgr->fadeSound(_handle, 0.0f, _fadeOutMs, 1, nullptr);
			return;
		}

		soundMgr->stopSound(_handle, true);
	} else if (_stopMethod == 2) {
		soundMgr->stopSound(_handle, true);
	}
}

void SoundSpec::updatePosition() {
	if (_handle && _is3D && _followModel) {
		Vec3 position;

		getPosition(&position);
		g_engine->getSoundMgr()->setSoundPosition(_handle, &position);
	}
}

void SoundSpec::getPosition(Vec3 *out) {
	if (_is3D && _followModel) {
		const BoundingBox *bounds = g_engine->getModelBoundingBox(_followModel);
		Vector3 corners[2] = { Vector3(bounds->min.x, bounds->min.y, bounds->min.z), Vector3(bounds->max.x, bounds->max.y, bounds->max.z) };
		float middle[3];

		corners[0].midpointOfPair(middle);
		out->x = middle[0];
		out->y = middle[1];
		out->z = middle[2];
	} else {
		*out = _position;
	}
}

SoundTrackPauseCookie::SoundTrackPauseCookie() {
	ClassInfo::registerObject("SoundTrackPauseCookie", this);
}

SoundTrackPauseCookie::SoundTrackPauseCookie(int dynamicCtor) {
	ClassInfo::registerObject("SoundTrackPauseCookie", this);
}

void *SoundTrackPauseCookie::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SoundTrackPauseCookie", kInstanceKindHeap);
}

SoundTrackPauseCookie::~SoundTrackPauseCookie() {
	ClassInfo::unregisterObject("SoundTrackPauseCookie", this);

	for (uint32 i = 0; i < _pausedSndTracks.size(); i++)
		delete _pausedSndTracks[i];
}

ClassInfo *SoundTrackPauseCookie::initClassInfo() {
	return new ClassInfo("SoundTrackPauseCookie", 3, 36, 500, reinterpret_cast<CreateInstanceFunction>(&SoundTrackPauseCookie::createInstance), reinterpret_cast<PersistCallbackFunction>(&SoundTrackPauseCookie::serializeFieldsCallback), nullptr, 0, nullptr);
}

void SoundTrackPauseCookie::addTrack(GConfigFile *track) {
	if (!track) {
		warning("SoundTrackPauseCookie::addTrack(): the track is null");
		return;
	}

	_pausedSndTracksNames.push_back(Common::String(track->getFileName()));
	_pausedSndTracks.push_back(track);
}

SoundTrackPauseCookie *SoundTrackPauseCookie::createInstance() {
	return new SoundTrackPauseCookie(0);
}

void SoundTrackPauseCookie::serializeFieldsCallback(SoundTrackPauseCookie *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SoundTrackPauseCookie::serializeFields(Persist *persist, int version) {
	persist->serializeStringVector("pausedSndTracksNames", &_pausedSndTracksNames, kScopePrefix);
	persistTracks(persist, "pausedSndTracks");

	if (persist->isSaving())
		return;

	for (uint32 i = 0; i < _pausedSndTracks.size(); i++) {
		if (i >= _pausedSndTracksNames.size()) {
			warning("SoundTrackPauseCookie::serializeFields(): track %u has no saved name", i);
			break;
		}

		GConfigFile *track = _pausedSndTracks[i];
		if (!track) {
			warning("SoundTrackPauseCookie::serializeFields(): track %u was not restored", i);
			continue;
		}

		if (Common::strlcpy(track->_fileName, _pausedSndTracksNames[i].c_str(), sizeof(track->_fileName)) >= sizeof(track->_fileName))
			warning("SoundTrackPauseCookie::serializeFields(): the name of track %u is too long", i);
	}
}

bool SoundTrackPauseCookie::persistTracks(Persist *persist, const char *name) {
	PersistScope scope(persist, name, kScopeObject);
	int32 count = (int32)_pausedSndTracks.size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);
	if (count < 0) {
		warning("SoundTrackPauseCookie::persistTracks(): negative count %d", count);
		count = 0;
	}

	_pausedSndTracks.resize(count, nullptr);

	if (!persist->persistVectorElements(_pausedSndTracks.begin(), _pausedSndTracks.end()))
		result = false;

	return result;
}

} // End of namespace Gk3

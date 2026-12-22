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
#include "gk3/base/vector3.h"
#include "gk3/sound/g_sound.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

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

} // End of namespace Gk3

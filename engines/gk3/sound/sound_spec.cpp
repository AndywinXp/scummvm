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

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/base/vector3.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/sound/g_sound_mgr.h"
#include "gk3/sound/sound_spec.h"

namespace Gk3 {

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

} // End of namespace Gk3

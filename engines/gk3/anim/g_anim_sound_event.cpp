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
#include "gk3/anim/g_anim_sound_event.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

GAnimSoundEvent::GAnimSoundEvent(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance) : GAnimEventsX(frame, kAnimEventSound, kAnimEventFlagPause | kAnimEventFlagResume | kAnimEventFlagAnimStopped), _channelType(channelType), _soundHandle(0), _volume(volume), _positional(positional), _position(*position), _model(model), _minDistance(minDistance), _maxDistance(maxDistance) {
	GResource::copyResourceName(_soundName, &_soundNameLength, name);
}

GAnimEventsX *GAnimSoundEvent::clone(GAnim *anim) {
	return new GAnimSoundEvent(_frame, _channelType, _soundName, _volume, _positional, &_position, _model, _minDistance, _maxDistance);
}

void GAnimSoundEvent::execute(GAnim *anim) {
	GSoundMgr *soundMgr = g_engine->getSoundMgr();
	int priority = 10 * _channelType;

	if (_positional) {
		Vec3 position = _position;

		if (_model) {
			const BoundingBox *bounds = g_engine->getModelBoundingBox(_model);
			Vec3 center;

			center.x = (bounds->max.x + bounds->min.x) * 0.5;
			center.y = (bounds->max.y + bounds->min.y) * 0.5;
			center.z = (bounds->max.z + bounds->min.z) * 0.5;

			position.x += center.x;
			position.y += center.y;
			position.z += center.z;
		}

		_soundHandle = soundMgr->playSound3D(_channelType, _soundName, (float)_volume, false, priority, &position, _minDistance, _maxDistance, nullptr);
	} else {
		_soundHandle = soundMgr->playSound2D(_channelType, _soundName, (float)_volume, false, priority, nullptr);
	}
}

void GAnimSoundEvent::preload() {
	g_engine->getSoundMgr()->preloadSound(_channelType, _soundName, _positional ? 1 : 0, false);

	if (_model)
		g_engine->getModel(_model)->load();
}

void GAnimSoundEvent::pause() {
	if (_soundHandle)
		g_engine->getSoundMgr()->pauseSound(_soundHandle);
}

void GAnimSoundEvent::resume() {
	if (_soundHandle)
		g_engine->getSoundMgr()->resumeSound(_soundHandle);
}

void GAnimSoundEvent::stopSound(bool immediate) {
	if (_soundHandle) {
		GSoundMgr *soundMgr = g_engine->getSoundMgr();

		if (g_engine->isInFatalError()) {
			soundMgr->stopSound(_soundHandle, immediate);
		} else {
			if (!immediate)
				soundMgr->setSoundFinishedNotify(_soundHandle, nullptr);

			soundMgr->fadeSound(_soundHandle, 0.0f, 500, 1, nullptr);
		}
	}
}

} // End of namespace Gk3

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
#include "gk3/game/actor_face_eyes_event.h"

namespace Gk3 {

ActorFaceEyesEvent::ActorFaceEyesEvent(int32 type) : ActorFaceEvent(type), _endTime(0), _duration(0), _notify(0, 0) {
}

ActorFaceEyesEvent::~ActorFaceEyesEvent() {
}

int32 ActorFaceEyesEvent::updateTime(int32 time) {
	if (_endTime != -1) {
		if (_endTime == 0)
			_endTime = time + _duration;

		if ((uint32)time >= (uint32)_endTime || !_duration)
			finish();
	}

	return 0;
}

void ActorFaceEyesEvent::finish() {
	Notify notify(_notify.getTarget(), _notify.getCode());

	g_engine->postNotify(&notify);
	_notify.setTarget(0);
	_notify.setCode(0);
}

void ActorFaceEyesEvent::assignFrom(const ActorFaceEyesEvent *other) {
	_type = other->_type;
	_endTime = other->_endTime;
	_duration = other->_duration;
	_notify = other->_notify;
}

} // End of namespace Gk3

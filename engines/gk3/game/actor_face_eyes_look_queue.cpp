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

#include "gk3/game/actor_face_eyes.h"
#include "gk3/game/actor_face_eyes_look_queue.h"

namespace Gk3 {

ActorFaceEyesLookQueue::ActorFaceEyesLookQueue(ActorFaceEyes *eyes) : _eyes(eyes) {
}

ActorFaceEyesLookQueue::~ActorFaceEyesLookQueue() {
}

void ActorFaceEyesLookQueue::onNotifyTarget(int code) {
	_eyes->onNotifyTarget(code);
}

void ActorFaceEyesLookQueue::updateTime(uint32 time) {
	_eyes->updateTime(time);
}

void ActorFaceEyesLookQueue::onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) {
	_eyes->onSlot10(event, mode);
}

void ActorFaceEyesLookQueue::onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) {
	_eyes->onSlot11(event, unused, mode);
}

void ActorFaceEyesLookQueue::startEvent(const RefPtr<ActorFaceEvent> &event) {
	_eyes->startEvent(event);
}

} // End of namespace Gk3

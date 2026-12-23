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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/anim/g_anim.h"
#include "gk3/base/vec3.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face_anim_event.h"
#include "gk3/game/actor_face_blink_event.h"
#include "gk3/game/actor_face_event.h"
#include "gk3/game/actor_face_eyes.h"
#include "gk3/game/actor_face_eyes_event.h"
#include "gk3/game/actor_face_eyes_glance_event.h"
#include "gk3/game/actor_face_eyes_look_at_event.h"
#include "gk3/game/actor_face_eyes_look_at_offset_event.h"
#include "gk3/game/actor_face_eyes_look_queue.h"
#include "gk3/game/actor_face_mouth.h"
#include "gk3/game/actor_face_mouth_shape_event.h"
#include "gk3/game/actor_face_pair_event.h"
#include "gk3/game/actor_face_timed_event.h"
#include "gk3/game/look_target.h"

namespace Gk3 {

ActorFaceEvent::ActorFaceEvent(int32 type) : _type(type), _notifyCode(kNotifyCodeBase + ++g_engine->getActorFaceEventNotifyCounter()) {
}

ActorFaceEvent::~ActorFaceEvent() {
}

int32 ActorFaceEvent::updateTime(int32 time) {
	return 0;
}

ActorFaceTimedEvent::ActorFaceTimedEvent(int32 type) : ActorFaceEvent(type), _lastTime(0) {
}

int32 ActorFaceTimedEvent::updateTime(int32 time) {
	if (!_lastTime)
		_lastTime = time;

	int32 elapsed = time - _lastTime;

	_lastTime = time;
	return advance(elapsed);
}

ActorFaceAnimEvent::ActorFaceAnimEvent() : ActorFaceTimedEvent(kActorFaceEventAnim) {
}

ActorFaceAnimEvent::~ActorFaceAnimEvent() {
}

void ActorFaceAnimEvent::setAnim(const RefPtr<GAnim> &anim) {
	_anim = anim;
}

int32 ActorFaceAnimEvent::advance(int32 elapsed) {
	if (_anim.get())
		_anim->advance(elapsed, 0);

	return 0;
}

ActorFacePairEvent::ActorFacePairEvent() : ActorFaceTimedEvent(kActorFaceEventPair), _firstAnimDone(false) {
}

ActorFacePairEvent::~ActorFacePairEvent() {
}

bool ActorFacePairEvent::equals(const ActorFacePairEvent *other) const {
	if (_animA.get() != other->_animA.get())
		return false;

	return _animB.get() == other->_animB.get();
}

void ActorFacePairEvent::setAnims(const RefPtr<GAnim> &first, const RefPtr<GAnim> &second) {
	_animA = first;
	_animB = second;
}

int32 ActorFacePairEvent::advance(int32 elapsed) {
	if (_animA.get())
		_animA->advance(elapsed, 0);

	if (_animB.get())
		_animB->advance(elapsed, 0);

	return 0;
}

ActorFaceBlinkEvent::ActorFaceBlinkEvent(int animHandle) : ActorFaceEvent(kActorFaceEventBlink), _animHandle(animHandle) {
}

ActorFaceBlinkEvent::~ActorFaceBlinkEvent() {
}

ActorFaceMouthShapeEvent::ActorFaceMouthShapeEvent(ActorFaceMouth *mouth, int spriteHandle) : ActorFaceEvent(kActorFaceEventMouthShape), _mouth(mouth), _spriteHandle(spriteHandle), _startTime(0) {
}

ActorFaceMouthShapeEvent::~ActorFaceMouthShapeEvent() {
}

int32 ActorFaceMouthShapeEvent::updateTime(int32 time) {
	if (_startTime) {
		if ((uint32)(time - _startTime) > 0x1F4)
			_mouth->cancelMouthShape();
	} else {
		_startTime = time;
	}

	return 0;
}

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

ActorFaceEyesGlanceEvent::ActorFaceEyesGlanceEvent() : ActorFaceEyesEvent(kActorFaceEventGlance) {
	leftLook.x = 0.0f;
	leftLook.y = 0.0f;
	rightLook.x = 0.0f;
	rightLook.y = 0.0f;
}

ActorFaceEyesGlanceEvent::~ActorFaceEyesGlanceEvent() {
}

void ActorFaceEyesGlanceEvent::setLooks(const Vec2 *left, const Vec2 *right) {
	leftLook = *left;
	rightLook = *right;
}

ActorFaceEyesLookAtEvent::ActorFaceEyesLookAtEvent(ActorFaceEyes *eyesComponent) : ActorFaceEvent(kActorFaceEventLookAt), eyes(eyesComponent), suppressLimitWarning(false) {
	lookRatio.x = 0.0f;
	lookRatio.y = 0.0f;
}

ActorFaceEyesLookAtEvent::~ActorFaceEyesLookAtEvent() {
}

void ActorFaceEyesLookAtEvent::assignFrom(const ActorFaceEyesLookAtEvent *other) {
	_type = other->_type;
	target = other->target;
	eyes = other->eyes;
	lookRatio = other->lookRatio;
	suppressLimitWarning = other->suppressLimitWarning;
}

int32 ActorFaceEyesLookAtEvent::updateTime(int32 time) {
	if (target.get() && eyes) {
		const float *position = target->getPosition();
		Vec3 direction;
		Vec2 outLeft;
		Vec2 outRight;

		direction.x = position[0];
		direction.y = position[1];
		direction.z = position[2];
		eyes->getOwner()->toHeadAndBodySpace(&direction.x, nullptr);

		if (!eyes->computeEyeAngles(&direction.x, &outLeft, &outRight, &lookRatio) && !suppressLimitWarning) {
			if (Gk3Engine::isDeveloperMode() && g_engine->getDebugManagerFlag(26))
				warning("Warning: actor %s unable to look with eyes - requested angle exceeds limits", eyes->getOwner()->getName());

			outRight.x = Vec2::zero.x;
			outRight.y = Vec2::zero.y;
			outLeft.x = Vec2::zero.x;
			outLeft.y = Vec2::zero.y;
		}

		eyes->setLook(&outLeft, &outRight, false);
	}

	return 0;
}

ActorFaceEyesLookAtOffsetEvent::ActorFaceEyesLookAtOffsetEvent(ActorFaceEyes *eyesComponent) : ActorFaceEyesEvent(kActorFaceEventLookAtOffset), eyes(eyesComponent), suppressLimitWarning(false) {
	lookRatio.x = 0.0f;
	lookRatio.y = 0.0f;
}

ActorFaceEyesLookAtOffsetEvent::~ActorFaceEyesLookAtOffsetEvent() {
}

void ActorFaceEyesLookAtOffsetEvent::assignFrom(const ActorFaceEyesLookAtOffsetEvent *other) {
	ActorFaceEyesEvent::assignFrom(other);
	target = other->target;
	eyes = other->eyes;
	lookRatio = other->lookRatio;
	suppressLimitWarning = other->suppressLimitWarning;
}

int32 ActorFaceEyesLookAtOffsetEvent::updateTime(int32 time) {
	ActorFaceEyesEvent::updateTime(time);

	if (target.get() && eyes && _duration) {
		const float *position = target->getPosition();
		Vec3 direction;
		Vec2 outLeft;
		Vec2 outRight;

		direction.x = position[0];
		direction.y = position[1];
		direction.z = position[2];
		eyes->getOwner()->toHeadAndBodySpace(&direction.x, nullptr);

		if (!eyes->computeEyeAngles(&direction.x, &outLeft, &outRight, &lookRatio) && !suppressLimitWarning) {
			if (Gk3Engine::isDeveloperMode() && g_engine->getDebugManagerFlag(26))
				warning("Warning: actor %s unable to look with eyes - requested angle exceeds limits", eyes->getOwner()->getName());

			outRight.x = Vec2::zero.x;
			outRight.y = Vec2::zero.y;
			outLeft.x = Vec2::zero.x;
			outLeft.y = Vec2::zero.y;
		}

		eyes->setLook(&outLeft, &outRight, false);
	}

	return 0;
}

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

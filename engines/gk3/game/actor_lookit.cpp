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

#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/actor_face_eyes.h"
#include "gk3/game/actor_lookit.h"
#include "gk3/game/actor_lookit_event.h"
#include "gk3/game/head_turn.h"
#include "gk3/game/look_target.h"

namespace Gk3 {

ActorLookit::ActorLookit() : EventQueue(), _actor(nullptr), _timeoutActive(false), _timeoutDuration(0), _timeoutDeadline(0) {
}

ActorLookit::~ActorLookit() {
}

void ActorLookit::setActor(Actor *actor) {
	_actor = actor;
}

void ActorLookit::lookAt(int eyesMode, int headMode, int bodyMode, const RefPtr<LookTarget> &target, int duration, int priority) {
	RefPtr<ActorLookitEvent> event(new ActorLookitEvent(this));
	bool queueEventNeeded = false;

	event->setEndTime(0);
	event->setDuration(duration);

	Notify eventNotify(static_cast<EventQueue *>(this), event->getNotifyCode());

	event->setNotify(&eventNotify);
	event->target = target;
	event->priority = priority;
	event->lowPriority = priority < 1;
	event->actor = _actor;
	event->face = nullptr;
	event->eyesMode = 0;
	event->head = nullptr;
	event->headMode = 0;
	event->bodyMode = bodyMode;

	if (_actor->isFaceAttached() && eyesMode) {
		ActorFace *face = _actor->getFace();
		ActorFaceEyes *eyes = face->getEyes();

		event->face = face;
		event->eyesMode = eyesMode;

		switch (eyesMode) {
		case 1:
			queueEventNeeded = true;
			break;

		case 2: {
			Vec2 left;
			Vec2 right;

			eyes->getLook(&left, &right);
			eyes->getLookQueue()->queueIdleEvent(duration, 2, nullptr);
			eyes->setLook(&left, &right, false);
			break;
		}

		case 3:
			eyes->getLookQueue()->queueIdleEvent(duration, 2, nullptr);
			eyes->setLook(&Vec2::zero, &Vec2::zero, false);
			break;

		case 4:
			eyes->getLookQueue()->stopIdleEvent();
			break;

		default:
			break;
		}
	}

	HeadTurn *head = _actor->getHead();
	if (head && headMode) {
		event->head = head;
		event->headMode = headMode;

		switch (headMode) {
		case 1:
			queueEventNeeded = true;
			break;

		case 2:
			head->turnByOffset(&Vec2::zero, duration, 2, nullptr);
			break;

		case 3:
			head->setAnglesAndQueueIdle(&Vec2::zero, duration, 2, nullptr);
			break;

		case 4:
			head->stopIdleEvent();
			break;

		default:
			break;
		}
	}

	if (bodyMode == 1) {
		queueEventNeeded = true;
	} else if (bodyMode > 1) {
		if (bodyMode <= 3)
			setTimeout(duration);
		else if (bodyMode == 4)
			_timeoutActive = false;
	}

	if (queueEventNeeded)
		queueEvent(event, priority, 0, 0, 0);
}

void ActorLookit::cancelLookAt() {
	RefPtr<ActorFaceEvent> current = getCurrentOrNextEvent();
	if (current.get() && current->getType() == kActorFaceEventLookAt)
		stop(0, nullptr);
}

void ActorLookit::setTimeout(int duration) {
	_timeoutDeadline = 0;
	_timeoutActive = true;
	_timeoutDuration = duration;
}

void ActorLookit::updateTime(uint32 time) {
	if (_timeoutActive) {
		if (_timeoutDeadline != -1) {
			if (!_timeoutDeadline)
				_timeoutDeadline = time + _timeoutDuration;

			if (time >= (uint32)_timeoutDeadline || !_timeoutDuration)
				_timeoutActive = false;
		}
	}

	EventQueue::updateTime(time);
}

void ActorLookit::onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) {
	if (event->getType() == kActorFaceEventLookAt)
		cancelLookEvent(event, mode);
}

void ActorLookit::onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) {
	if (event->getType() == kActorFaceEventLookAt)
		cancelLookEvent(event, mode);
}

void ActorLookit::startEvent(const RefPtr<ActorFaceEvent> &event) {
	ActorLookitEvent *lookEvent = static_cast<ActorLookitEvent *>(event.get());
	if (lookEvent->getType() == kActorFaceEventLookAt) {
		if (lookEvent->eyesMode)
			lookEvent->face->lookAt(lookEvent->target, lookEvent->lowPriority, lookEvent->priority);

		if (lookEvent->headMode) {
			Vec2 angles;

			lookEvent->head->computeLookAngles(&angles, lookEvent->target.get()->getPosition());
			lookEvent->head->lookAtAngles(&angles, lookEvent->lowPriority, lookEvent->priority, true);
		}
	}
}

void ActorLookit::onNotifyTarget(int code) {
	EventQueue::onNotifyTarget(code);

	RefPtr<ActorFaceEvent> current = getCurrentOrNextEvent();
	if (current.get() && current->getNotifyCode() == code && current->getType() == kActorFaceEventLookAt)
		cancelLookEvent(current, 0);
}

void ActorLookit::cancelLookEvent(const RefPtr<ActorFaceEvent> &event, int mode) {
	ActorLookitEvent *lookEvent = static_cast<ActorLookitEvent *>(event.get());
	if (lookEvent->getType() == kActorFaceEventLookAt) {
		if (lookEvent->eyesMode && lookEvent->face->getEyes()->getLookQueue()->containsEvent(kActorFaceEventLookAt))
			lookEvent->face->getEyes()->cancelLookAt();

		if (lookEvent->headMode && lookEvent->head->containsEvent(kActorFaceEventLookAt))
			lookEvent->head->stopLookAt();
	}

	advance();
}

} // End of namespace Gk3

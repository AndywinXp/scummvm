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
#include "gk3/anim/g_anim.h"
#include "gk3/base/notify.h"
#include "gk3/game/actor_face_anim_event.h"
#include "gk3/game/actor_face_component.h"
#include "gk3/game/actor_face_pair_event.h"
#include "gk3/graphics/g_sprite.h"

namespace Gk3 {

ActorFaceComponent::ActorFaceComponent(int16 type, int flags) : SpriteNode(type, flags), _owner(nullptr) {
}

ActorFaceComponent::~ActorFaceComponent() {
}

bool ActorFaceComponent::attach(Actor *owner, const RefPtr<FaceData> &faceData) {
	if (!owner && _owner) {
		setSpriteHandle(0);
		stopAll(2, nullptr);
	}

	_owner = owner;
	_faceData = faceData;
	return true;
}

bool ActorFaceComponent::isAttached() {
	return _owner && _faceData.get();
}

void ActorFaceComponent::preloadTexture(const char *name) {
	int handle = g_engine->getSprite(name, 0, 1);

	g_engine->getSpriteObject(handle)->load();
}

void ActorFaceComponent::acquireTexture(const char *name) {
	int handle = g_engine->getSprite(name, 0, 1);

	g_engine->getSpriteObject(handle)->lock();
}

void ActorFaceComponent::releaseTexture(const char *name) {
	int handle = g_engine->getSprite(name, 0, 1);

	g_engine->getSpriteObject(handle)->unlock();
}

void ActorFaceComponent::setMood(const RefPtr<GAnim> &on, const RefPtr<GAnim> &off) {
	RefPtr<ActorFacePairEvent> pair(new ActorFacePairEvent());

	pair->setAnims(on, off);

	RefPtr<ActorFaceEvent> current = getCurrentOrNextEvent();
	if (!current.get() || current->getType() != kActorFaceEventPair || !static_cast<ActorFacePairEvent *>(current.get())->equals(pair.get()))
		queueEvent(pair, 1, 0, 0, 0);
}

void ActorFaceComponent::playExpression(const RefPtr<GAnim> &anim) {
	RefPtr<ActorFaceAnimEvent> expression(new ActorFaceAnimEvent());

	expression->setAnim(anim);

	RefPtr<ActorFaceEvent> current = getCurrentOrNextEvent();
	if (!current.get() || current->getType() != kActorFaceEventAnim || static_cast<ActorFaceAnimEvent *>(current.get())->getAnim().get() != expression->getAnim().get())
		queueEvent(expression, 1, 0, 0, 0);
}

void ActorFaceComponent::onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) {
	stopEvent(event, mode);
}

void ActorFaceComponent::onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) {
	stopEvent(event, mode);
}

void ActorFaceComponent::startEvent(const RefPtr<ActorFaceEvent> &event) {
	if (event->getType() == kActorFaceEventPair) {
		ActorFacePairEvent *pair = static_cast<ActorFacePairEvent *>(event.get());
		if (pair->getFirstAnim().get()) {
			Notify notify(static_cast<EventQueue *>(this), event->getNotifyCode());

			pair->getFirstAnim()->play(0, &notify);
			pair->setFirstAnimDone(false);
		} else {
			advance();
			pair->setFirstAnimDone(true);
		}
	} else if (event->getType() == kActorFaceEventAnim) {
		ActorFaceAnimEvent *expression = static_cast<ActorFaceAnimEvent *>(event.get());
		Notify notify(static_cast<EventQueue *>(this), event->getNotifyCode());

		expression->getAnim()->play(0, &notify);
	}
}

void ActorFaceComponent::onNotifyTarget(int code) {
	EventQueue::onNotifyTarget(code);

	RefPtr<ActorFaceEvent> current = getCurrentOrNextEvent();
	if (current.get() && current->getNotifyCode() == code) {
		if (current->getType() == kActorFaceEventPair) {
			ActorFacePairEvent *pair = static_cast<ActorFacePairEvent *>(current.get());
			if (!pair->isFirstAnimDone())
				pair->setFirstAnimDone(true);
			else
				advance();
		} else if (current->getType() == kActorFaceEventAnim) {
			advance();
		}
	}
}

void ActorFaceComponent::stopEvent(const RefPtr<ActorFaceEvent> &event, int mode) {
	if (event->getType() != kActorFaceEventPair) {
		if (event->getType() == kActorFaceEventAnim && mode == 2) {
			static_cast<ActorFaceAnimEvent *>(event.get())->getAnim()->stop(0, 0);
			advance();
		}

		return;
	}

	ActorFacePairEvent *pair = static_cast<ActorFacePairEvent *>(event.get());
	if (pair->getFirstAnim().get()) {
		pair->getFirstAnim()->stop(0, 0);
		pair->setFirstAnimDone(true);
	}

	if (pair->getSecondAnim().get()) {
		if (mode == 2) {
			pair->getSecondAnim()->play(0, nullptr);
			pair->getSecondAnim()->stop(0, 0);
			advance();
		} else {
			Notify notify(static_cast<EventQueue *>(this), event->getNotifyCode());

			pair->getSecondAnim()->play(0, &notify);
		}
	}
}

} // End of namespace Gk3

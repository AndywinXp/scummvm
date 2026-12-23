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
#include "gk3/base/notify.h"
#include "gk3/base/rect.h"
#include "gk3/game/actor_face_blink_event.h"
#include "gk3/game/actor_face_eyelids.h"

namespace Gk3 {

ActorFaceEyelids::ActorFaceEyelids(int16 type, int flags) : ActorFaceComponent(type, flags), _defaultSpriteHandle(0), _nextBlinkTime(0) {
}

ActorFaceEyelids::~ActorFaceEyelids() {
}

bool ActorFaceEyelids::attach(Actor *owner, const RefPtr<FaceData> &faceData) {
	if (!ActorFaceComponent::attach(owner, faceData))
		return false;

	if (owner && (faceData->eyelids.eyelidsOffset.x != 0 || faceData->eyelids.eyelidsOffset.y != 0)) {
		const FaceEyelidsData *eyelids = &getFaceDataRef()->eyelids;

		_defaultSpriteHandle = g_engine->getSprite(eyelids->eyelidsName.c_str(), 0, 1);

		const Point *size = g_engine->getSpriteSize(_defaultSpriteHandle);
		Rect rect(eyelids->eyelidsOffset.x, eyelids->eyelidsOffset.y, eyelids->eyelidsOffset.x + size->x, eyelids->eyelidsOffset.y + size->y);

		setRect(&rect);
		setSpriteHandle(_defaultSpriteHandle);
		setColorKey(&eyelids->eyelidsBlitFx);
	}

	return true;
}

void ActorFaceEyelids::resetBlinkTimer() {
	_nextBlinkTime = 0;
}

void ActorFaceEyelids::blink(int animHandle, bool immediate) {
	if (g_engine->getDebugManagerFlag(4))
		return;

	int handle = animHandle;
	if (!handle) {
		Common::String animName = getFaceDataRef()->eyelids.pickBlinkAnim();
		if (animName.size() != 0)
			handle = g_engine->loadAnimHandle(animName.c_str(), -1, 0);
	}

	if (immediate) {
		GAnim *anim = g_engine->getAnim(handle);
		if (anim)
			anim->load();
		else
			warning("ActorFaceEyelids::blink(): no animation to load");
	} else if (handle) {
		RefPtr<ActorFaceBlinkEvent> event(new ActorFaceBlinkEvent(handle));

		queueEvent(event, 0, 0, 0, 0);
	}
}

void ActorFaceEyelids::setTexture(int id, const char *name, const BlitFx *colorKey) {
	setSpriteHandle(g_engine->getSprite(name, 0, 1));
	setColorKey(colorKey);
}

void ActorFaceEyelids::resetTexture(int id) {
	setSpriteHandle(_defaultSpriteHandle);

	if (isAttached())
		setColorKey(&getFaceDataRef()->eyelids.eyelidsBlitFx);
}

void ActorFaceEyelids::updateTime(uint32 time) {
	EventQueue::updateTime(time);

	if (isAttached()) {
		if (time > _nextBlinkTime) {
			if (_nextBlinkTime != 0 && isNoPriorityEventWaiting())
				blink(0, false);

			_nextBlinkTime = time + getFaceDataRef()->eyelids.getRandomBlinkDelay();
		}
	}
}

void ActorFaceEyelids::onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) {
	ActorFaceComponent::onSlot10(event, mode);
	stopEvent(event, mode);
}

void ActorFaceEyelids::onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) {
	ActorFaceComponent::onSlot11(event, unused, mode);
	stopEvent(event, mode);
}

void ActorFaceEyelids::startEvent(const RefPtr<ActorFaceEvent> &event) {
	ActorFaceComponent::startEvent(event);

	if (event->getType() == kActorFaceEventBlink) {
		ActorFaceBlinkEvent *blinkEvent = static_cast<ActorFaceBlinkEvent *>(event.get());
		if (blinkEvent->getAnimHandle()) {
			Notify notify(static_cast<EventQueue *>(this), event->getNotifyCode());

			g_engine->playAnim(blinkEvent->getAnimHandle(), 0, &notify);
		} else {
			advance();
		}
	}
}

void ActorFaceEyelids::onNotifyTarget(int code) {
	ActorFaceComponent::onNotifyTarget(code);

	RefPtr<ActorFaceEvent> current = getCurrentOrNextEvent();
	if (current.get() && current->getNotifyCode() == code && current->getType() == kActorFaceEventBlink) {
		static_cast<ActorFaceBlinkEvent *>(current.get())->clearAnimHandle();
		advance();
		_nextBlinkTime = 0;
	}
}

void ActorFaceEyelids::stopEvent(const RefPtr<ActorFaceEvent> &event, int mode) {
	if (event->getType() == kActorFaceEventBlink) {
		if (mode == 2) {
			int animHandle = static_cast<ActorFaceBlinkEvent *>(event.get())->getAnimHandle();
			if (animHandle)
				g_engine->stopAnim(animHandle, 0, 0);

			advance();
		}
	} else {
		_nextBlinkTime = 0;
	}
}

} // End of namespace Gk3

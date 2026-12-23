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
#include "gk3/game/actor.h"
#include "gk3/game/actor_face_anim_event.h"
#include "gk3/game/actor_face_blink_event.h"
#include "gk3/game/actor_face_component.h"
#include "gk3/game/actor_face_eyelids.h"
#include "gk3/game/actor_face_forehead.h"
#include "gk3/game/actor_face_mouth.h"
#include "gk3/game/actor_face_mouth_shape_event.h"
#include "gk3/game/actor_face_pair_event.h"
#include "gk3/game/actor_face_state_set.h"
#include "gk3/game/character_data.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"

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

ActorFaceForehead::ActorFaceForehead(int16 type, int flags) : ActorFaceComponent(type, flags), _defaultSpriteHandle(0) {
}

ActorFaceForehead::~ActorFaceForehead() {
}

bool ActorFaceForehead::attach(Actor *owner, const RefPtr<FaceData> &faceData) {
	if (!ActorFaceComponent::attach(owner, faceData))
		return false;

	if (owner && (faceData->forehead.foreheadOffset.x != 0 || faceData->forehead.foreheadOffset.y != 0)) {
		const FaceForeheadData *forehead = &getFaceDataRef()->forehead;

		_defaultSpriteHandle = g_engine->getSprite(forehead->foreheadName.c_str(), 0, 1);

		const Point *size = g_engine->getSpriteSize(_defaultSpriteHandle);
		Rect rect(forehead->foreheadOffset.x, forehead->foreheadOffset.y, forehead->foreheadOffset.x + size->x, forehead->foreheadOffset.y + size->y);

		setRect(&rect);
		setSpriteHandle(_defaultSpriteHandle);
	}

	return true;
}

void ActorFaceForehead::setTexture(int id, const char *name, const BlitFx *colorKey) {
	setSpriteHandle(g_engine->getSprite(name, 0, 1));
	setColorKey(colorKey);
}

void ActorFaceForehead::resetTexture(int id) {
	setSpriteHandle(_defaultSpriteHandle);
	clearColorKey();
}

ActorFaceMouth::ActorFaceMouth(int16 type, int flags) : ActorFaceComponent(type, flags) {
	_mouthSprite.assign(0);
}

ActorFaceMouth::~ActorFaceMouth() {
	_mouthSprite.release();
}

bool ActorFaceMouth::attach(Actor *owner, const RefPtr<FaceData> &faceData) {
	if (!ActorFaceComponent::attach(owner, faceData))
		return false;

	setSpriteHandle(0);
	_mouthSprite.assign(0);

	if (owner && faceData->mouth.mouthRect != Rect::zero)
		setRect(&getFaceDataRef()->mouth.mouthRect);

	return true;
}

bool ActorFaceMouth::isAttached() {
	return ActorFaceComponent::isAttached() && _mouthSprite.getHandle();
}

void ActorFaceMouth::createMouthSprite(GSurface *source) {
	if (_owner) {
		const Rect *rect = getRect();
		if (rect->left < rect->right && rect->top < rect->bottom) {
			Common::String name = Common::String(_owner->getName()) + "!Mouth";
			int handle = g_engine->createSprite(name.c_str(), rect->right - rect->left, rect->bottom - rect->top, 1);

			setSpriteHandle(handle);
			_mouthSprite.release();
			_mouthSprite.assign(handle);
			g_engine->getSpriteObject(handle)->setVisible(false);
			g_engine->getSpriteObject(_mouthSprite.getHandle())->getSurface()->blit(source, 0, 0, rect, nullptr);
		}
	}
}

int ActorFaceMouth::getMouthShapeSprite(const char *shape) {
	Common::String name = _owner->getCharacterData()->mouthName + "_" + shape;
	return g_engine->getSprite(name.c_str(), 0, 1);
}

void ActorFaceMouth::setMouthShape(const char *shape) {
	int spriteHandle = getMouthShapeSprite(shape);
	RefPtr<ActorFaceEvent> first = getFirstQueuedEvent();
	if (first.get() && first->getType() == kActorFaceEventMouthShape) {
		ActorFaceMouthShapeEvent *shapeEvent = static_cast<ActorFaceMouthShapeEvent *>(first.get());

		shapeEvent->setSpriteHandle(spriteHandle);
		shapeEvent->resetStartTime();
		setSpriteHandle(spriteHandle);
	} else {
		RefPtr<ActorFaceMouthShapeEvent> event(new ActorFaceMouthShapeEvent(this, spriteHandle));

		queueEvent(event, 2, 2, 0, 0);
	}
}

void ActorFaceMouth::cancelMouthShape() {
	RefPtr<ActorFaceEvent> first = getFirstQueuedEvent();
	if (first.get() && first->getType() == kActorFaceEventMouthShape)
		stop(0, nullptr);
}

void ActorFaceMouth::setTexture(int id, const char *name, const BlitFx *colorKey) {
	setSpriteHandle(g_engine->getSprite(name, 0, 1));
}

void ActorFaceMouth::resetTexture(int id) {
	setSpriteHandle(_mouthSprite.getHandle());
}

void ActorFaceMouth::onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) {
	ActorFaceComponent::onSlot10(event, mode);

	if (event->getType() == kActorFaceEventMouthShape) {
		setSpriteHandle(_mouthSprite.getHandle());
		advance();
	}
}

void ActorFaceMouth::onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) {
	ActorFaceComponent::onSlot11(event, unused, mode);

	if (event->getType() == kActorFaceEventMouthShape) {
		setSpriteHandle(_mouthSprite.getHandle());

		if (mode != 2)
			advance();
	}
}

void ActorFaceMouth::startEvent(const RefPtr<ActorFaceEvent> &event) {
	ActorFaceComponent::startEvent(event);

	if (event->getType() == kActorFaceEventMouthShape)
		setSpriteHandle(static_cast<ActorFaceMouthShapeEvent *>(event.get())->getSpriteHandle());
}

ActorFaceStateSet::ActorFaceStateSet() : animHandle(0) {
}

ActorFaceStateSet::~ActorFaceStateSet() {
}

} // End of namespace Gk3

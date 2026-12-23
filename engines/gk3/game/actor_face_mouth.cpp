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
#include "gk3/base/rect.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face_mouth.h"
#include "gk3/game/actor_face_mouth_shape_event.h"
#include "gk3/game/character_data.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"

namespace Gk3 {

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

} // End of namespace Gk3

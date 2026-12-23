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
#include "gk3/anim/g_anim_events_x_lip_synch.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/animator.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/interface/app.h"

namespace Gk3 {

GAnimEventsXLipSynch::GAnimEventsXLipSynch(int32 frame, int actorId, const char *mouthShapeName, int mouthSpriteHandle) : GAnimEventsXDerived(frame, 0, kAnimEventXLipSynch), _actorId(actorId), _mouthShapeName(mouthShapeName), _mouthSpriteHandle(mouthSpriteHandle) {
}

GAnimEventsXLipSynch::GAnimEventsXLipSynch(const GAnimEventsXLipSynch *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _actorId(source->_actorId), _mouthShapeName(source->_mouthShapeName), _mouthSpriteHandle(source->_mouthSpriteHandle) {
}

GAnimEventsX *GAnimEventsXLipSynch::clone(GAnim *anim) {
	return new GAnimEventsXLipSynch(this);
}

GAnimEventsXLipSynch *GAnimEventsXLipSynch::parseLipSynch(int32 frame, char *text) {
	char actorName[32];
	char shapeName[20];
	char *next = Gk3Engine::getNextToken(actorName, 32, text);
	if (next && Gk3Engine::getNextToken(shapeName, 20, next)) {
		Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
		if (actor && Gk3Engine::getActorFace(actor)) {
			int spriteHandle = actor->getFace()->getMouth()->getMouthShapeSprite(shapeName);
			return new GAnimEventsXLipSynch(frame, actor->getNoun(), shapeName, spriteHandle);
		}
	}

	return nullptr;
}

void GAnimEventsXLipSynch::execute(GAnim *anim) {
	Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
	if (actor && actor->isFaceAttached())
		actor->getFace()->getMouth()->setMouthShape(_mouthShapeName.c_str());
}

void GAnimEventsXLipSynch::preload() {
	g_engine->getSpriteObject(_mouthSpriteHandle)->load();
}

void GAnimEventsXLipSynch::acquire() {
	g_engine->getSpriteObject(_mouthSpriteHandle)->lock();
}

void GAnimEventsXLipSynch::release() {
	g_engine->getSpriteObject(_mouthSpriteHandle)->unlock();
}

} // End of namespace Gk3

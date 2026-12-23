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
#include "gk3/anim/g_anim_events_x_blink.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/animator.h"
#include "gk3/interface/app.h"

namespace Gk3 {

GAnimEventsXBlink::GAnimEventsXBlink(int32 frame, int actorId, int blinkAnimHandle) : GAnimEventsXDerived(frame, 0, kAnimEventXBlink), _actorId(actorId), _blinkAnimHandle(blinkAnimHandle) {
}

GAnimEventsXBlink::GAnimEventsXBlink(const GAnimEventsXBlink *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _actorId(source->_actorId), _blinkAnimHandle(source->_blinkAnimHandle) {
}

GAnimEventsX *GAnimEventsXBlink::clone(GAnim *anim) {
	return new GAnimEventsXBlink(this);
}

GAnimEventsX *GAnimEventsXBlink::parse(int32 frame, char *text) {
	char actorName[32];
	char animName[32];
	char *next = Gk3Engine::getNextToken(actorName, 32, text);
	if (next) {
		Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
		if (actor && Gk3Engine::getActorFace(actor)) {
			int animHandle = 0;

			if (Gk3Engine::getNextToken(animName, 32, next))
				animHandle = Gk3Engine::getAnimationHandleByName(animName, -1);

			return new GAnimEventsXBlink(frame, actor->getNoun(), animHandle);
		}
	}

	return nullptr;
}

void GAnimEventsXBlink::execute(GAnim *anim) {
	Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
	if (actor && actor->isFaceAttached())
		actor->getFace()->getEyelids()->blink(_blinkAnimHandle, false);
}

void GAnimEventsXBlink::preload() {
	if (_blinkAnimHandle)
		g_engine->getAnim(_blinkAnimHandle)->load();
}

void GAnimEventsXBlink::acquire() {
	if (_blinkAnimHandle)
		g_engine->getAnim(_blinkAnimHandle)->lock();
}

void GAnimEventsXBlink::release() {
	if (_blinkAnimHandle)
		g_engine->getAnim(_blinkAnimHandle)->unlock();
}

} // End of namespace Gk3

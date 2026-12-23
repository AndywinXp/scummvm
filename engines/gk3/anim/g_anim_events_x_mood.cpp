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
#include "gk3/anim/g_anim_events_x_mood.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/animator.h"
#include "gk3/interface/app.h"

namespace Gk3 {

GAnimEventsXMood::GAnimEventsXMood(int32 frame, int actorId, const char *moodName, bool isMood) : GAnimEventsXDerived(frame, 0, kAnimEventXMood), _actorId(actorId), _moodName(moodName), _isMood(isMood) {
}

GAnimEventsXMood::GAnimEventsXMood(const GAnimEventsXMood *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _actorId(source->_actorId), _moodName(source->_moodName), _isMood(source->_isMood) {
}

GAnimEventsX *GAnimEventsXMood::clone(GAnim *anim) {
	return new GAnimEventsXMood(this);
}

GAnimEventsX *GAnimEventsXMood::parseWithKind(int32 frame, char *text, bool isMood) {
	char actorName[32];
	char moodName[32];
	char *next = Gk3Engine::getNextToken(actorName, 32, text);
	if (next && Gk3Engine::getNextToken(moodName, 32, next)) {
		Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
		if (actor && Gk3Engine::getActorFace(actor))
			return new GAnimEventsXMood(frame, actor->getNoun(), moodName, isMood);
	}

	return nullptr;
}

GAnimEventsX *GAnimEventsXMood::parseMood(int32 frame, char *text) {
	return parseWithKind(frame, text, true);
}

GAnimEventsX *GAnimEventsXMood::parseExpression(int32 frame, char *text) {
	return parseWithKind(frame, text, false);
}

void GAnimEventsXMood::execute(GAnim *anim) {
	Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
	if (actor) {
		if (!_isMood) {
			if (actor->isFaceAttached())
				actor->getFace()->playExpression(_moodName.c_str());
		} else if (actor->isFaceAttached()) {
			actor->getFace()->setMood(_moodName.c_str());
		}
	}
}

void GAnimEventsXMood::preload() {
	Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
	if (actor) {
		if (!_isMood) {
			if (actor->isFaceAttached())
				actor->getFace()->preloadExpression(_moodName.c_str());
		} else if (actor->isFaceAttached()) {
			actor->getFace()->preloadMood(_moodName.c_str());
		}
	}
}

} // End of namespace Gk3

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
#include "gk3/anim/g_anim_events_x_glance.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/animator.h"
#include "gk3/interface/app.h"

namespace Gk3 {

GAnimEventsXGlance::GAnimEventsXGlance(int32 frame, int actorId, int32 lookX, int32 lookY, int32 durationFrames) : GAnimEventsXDerived(frame, 0, kAnimEventXGlance), _actorId(actorId), _leftEyeLook(lookX, lookY), _rightEyeLook(lookX, lookY), _durationFrames(durationFrames) {
}

GAnimEventsXGlance::GAnimEventsXGlance(int32 frame, int actorId, int32 leftX, int32 leftY, int32 rightX, int32 rightY, int32 durationFrames) : GAnimEventsXDerived(frame, 0, kAnimEventXGlance), _actorId(actorId), _leftEyeLook(leftX, leftY), _rightEyeLook(rightX, rightY), _durationFrames(durationFrames) {
}

GAnimEventsXGlance::GAnimEventsXGlance(const GAnimEventsXGlance *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _actorId(source->_actorId), _leftEyeLook(source->_leftEyeLook), _rightEyeLook(source->_rightEyeLook), _durationFrames(source->_durationFrames) {
}

GAnimEventsX *GAnimEventsXGlance::clone(GAnim *anim) {
	return new GAnimEventsXGlance(this);
}

GAnimEventsX *GAnimEventsXGlance::parse(int32 frame, char *text) {
	char actorName[32];
	char *next = Gk3Engine::getNextToken(actorName, 32, text);
	if (next) {
		Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
		if (actor && Gk3Engine::getActorFace(actor)) {
			int32 leftX;
			int32 leftY;
			int32 duration;
			int32 rightX;
			int32 rightY;
			char *cursor = Gk3Engine::parseNextInt(&leftX, next);
			if (cursor) {
				cursor = Gk3Engine::parseNextInt(&leftY, cursor);
				if (cursor) {
					cursor = Gk3Engine::parseNextInt(&duration, cursor);
					if (cursor) {
						char *more = Gk3Engine::parseNextInt(&rightX, cursor);
						if (more && Gk3Engine::parseNextInt(&rightY, more))
							return new GAnimEventsXGlance(frame, actor->getNoun(), leftX, leftY, rightX, rightY, duration);

						return new GAnimEventsXGlance(frame, actor->getNoun(), leftX, leftY, duration);
					}
				}
			}
		}
	}

	return nullptr;
}

void GAnimEventsXGlance::execute(GAnim *anim) {
	Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
	if (actor) {
		int32 durationMs = _durationFrames * anim->getFrameRate();

		if (actor->isFaceAttached())
			actor->getFace()->getEyes()->glance(&_leftEyeLook.x, &_rightEyeLook.x, durationMs, 1, nullptr);
	}
}

} // End of namespace Gk3

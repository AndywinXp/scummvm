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
#include "gk3/anim/g_anim_events_x_actor_cue.h"
#include "gk3/base/notify.h"
#include "gk3/game/actor.h"
#include "gk3/game/animator.h"
#include "gk3/interface/app.h"

namespace Gk3 {

GAnimEventsXActorCue::GAnimEventsXActorCue(int32 frame, int actorId) : GAnimEventsXDerived(frame, 0, kAnimEventXActorCue), _actorId(actorId) {
}

GAnimEventsXActorCue::GAnimEventsXActorCue(const GAnimEventsXActorCue *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _actorId(source->_actorId) {
}

GAnimEventsX *GAnimEventsXActorCue::clone(GAnim *anim) {
	return new GAnimEventsXActorCue(this);
}

GAnimEventsXActorCue *GAnimEventsXActorCue::parseActorCue(int32 frame, char *name) {
	int actorNoun = Gk3Engine::getCharacterNounByName(name);
	if (actorNoun)
		return new GAnimEventsXActorCue(frame, actorNoun);

	return nullptr;
}

void GAnimEventsXActorCue::execute(GAnim *anim) {
	Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
	if (actor) {
		Notify notify(0, 0);

		actor->callToAttention(&notify, true);
	}
}

} // End of namespace Gk3

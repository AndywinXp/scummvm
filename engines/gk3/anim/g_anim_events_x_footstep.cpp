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
#include "gk3/anim/g_anim_events_x_footstep.h"
#include "gk3/game/actor.h"
#include "gk3/game/animator.h"
#include "gk3/interface/app.h"

namespace Gk3 {

GAnimEventsXFootstep::GAnimEventsXFootstep(int32 frame, int actorId, bool isFootstep) : GAnimEventsXDerived(frame, 0, kAnimEventXFootstep), _actorId(actorId), _isFootstep(isFootstep) {
}

GAnimEventsXFootstep::GAnimEventsXFootstep(const GAnimEventsXFootstep *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _actorId(source->_actorId), _isFootstep(source->_isFootstep) {
}

GAnimEventsX *GAnimEventsXFootstep::clone(GAnim *anim) {
	return new GAnimEventsXFootstep(this);
}

GAnimEventsXFootstep *GAnimEventsXFootstep::create(int32 frame, char *name, bool isFootstep) {
	int actorNoun = Gk3Engine::getCharacterNounByName(name);
	if (actorNoun)
		return new GAnimEventsXFootstep(frame, actorNoun, isFootstep);

	return nullptr;
}

GAnimEventsXFootstep *GAnimEventsXFootstep::parseFootstep(int32 frame, char *name) {
	return create(frame, name, true);
}

GAnimEventsXFootstep *GAnimEventsXFootstep::parseFootscuff(int32 frame, char *name) {
	return create(frame, name, false);
}

void GAnimEventsXFootstep::execute(GAnim *anim) {
	Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
	if (actor) {
		if (_isFootstep)
			actor->playFootstepSound();
		else
			actor->playFootscuffSound();
	}
}

} // End of namespace Gk3

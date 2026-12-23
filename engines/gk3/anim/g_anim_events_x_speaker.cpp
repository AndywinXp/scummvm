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

#include "common/str.h"

#include "gk3/gk3.h"
#include "gk3/anim/g_anim.h"
#include "gk3/anim/g_anim_events_x_speaker.h"
#include "gk3/game/actor.h"
#include "gk3/game/animator.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/interface/app.h"

namespace Gk3 {

GAnimEventsXSpeaker::GAnimEventsXSpeaker(int32 frame, int speakerNoun) : GAnimEventsXDerived(frame, 0, kAnimEventXSpeaker), _speakerNoun(speakerNoun) {
}

GAnimEventsXSpeaker::GAnimEventsXSpeaker(const GAnimEventsXSpeaker *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _speakerNoun(source->_speakerNoun) {
}

GAnimEventsX *GAnimEventsXSpeaker::clone(GAnim *anim) {
	return new GAnimEventsXSpeaker(this);
}

GAnimEventsX *GAnimEventsXSpeaker::parse(int32 frame, char *text) {
	char name[32];
	int speakerNoun = 0;

	if (!Gk3Engine::getNextToken(name, 32, text))
		return nullptr;

	if (!Gk3Engine::stringsEqualIgnoreCase(name, "UNKNOWN")) {
		uint32 length = strlen(name);
		if (length > 3) {
			char *suffix = &name[length - 3];
			if (!scumm_stricmp(suffix, "_VO"))
				*suffix = 0;
		}

		speakerNoun = Gk3Engine::getCharacterNounByName(name);
	}

	return new GAnimEventsXSpeaker(frame, speakerNoun);
}

void GAnimEventsXSpeaker::execute(GAnim *anim) {
	DialogueMgr *dialogueMgr = g_engine->getApp()->getDialogueMgr();

	if (_speakerNoun) {
		Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_speakerNoun);
		if (actor)
			dialogueMgr->setSpeakerActor(anim->getName(), actor);
		else
			dialogueMgr->setSpeakerNoun(anim->getName(), _speakerNoun);
	} else {
		dialogueMgr->clearSpeaker(anim->getName());
	}
}

} // End of namespace Gk3

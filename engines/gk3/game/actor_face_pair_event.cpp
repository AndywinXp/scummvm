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

#include "gk3/anim/g_anim.h"
#include "gk3/game/actor_face_pair_event.h"

namespace Gk3 {

ActorFacePairEvent::ActorFacePairEvent() : ActorFaceTimedEvent(kActorFaceEventPair), _firstAnimDone(false) {
}

ActorFacePairEvent::~ActorFacePairEvent() {
}

bool ActorFacePairEvent::equals(const ActorFacePairEvent *other) const {
	if (_animA.get() != other->_animA.get())
		return false;

	return _animB.get() == other->_animB.get();
}

void ActorFacePairEvent::setAnims(const RefPtr<GAnim> &first, const RefPtr<GAnim> &second) {
	_animA = first;
	_animB = second;
}

int32 ActorFacePairEvent::advance(int32 elapsed) {
	if (_animA.get())
		_animA->advance(elapsed, 0);

	if (_animB.get())
		_animB->advance(elapsed, 0);

	return 0;
}

} // End of namespace Gk3

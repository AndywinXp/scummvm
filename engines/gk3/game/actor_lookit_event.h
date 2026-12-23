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

#ifndef GK3_GAME_ACTOR_LOOKIT_EVENT_H
#define GK3_GAME_ACTOR_LOOKIT_EVENT_H

#include "common/scummsys.h"

#include "gk3/game/actor_face_eyes_event.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class Actor;
class ActorFace;
class ActorLookit;
class HeadTurn;
class LookTarget;

class ActorLookitEvent : public ActorFaceEyesEvent {
public:
	explicit ActorLookitEvent(ActorLookit *lookitQueue);
	~ActorLookitEvent() override;

	int32 updateTime(int32 time) override;

	RefPtr<LookTarget> target;
	int priority;
	bool lowPriority;
	Actor *actor;
	ActorLookit *lookit;
	ActorFace *face;
	int eyesMode;
	HeadTurn *head;
	int headMode;
	int bodyMode;
};

} // End of namespace Gk3

#endif // GK3_GAME_ACTOR_LOOKIT_EVENT_H

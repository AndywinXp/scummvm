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

#ifndef GK3_GAME_ACTOR_FACE_EVENT_H
#define GK3_GAME_ACTOR_FACE_EVENT_H

#include "common/scummsys.h"

namespace Gk3 {

enum ActorFaceEventType {
	kActorFaceEventPair = 0,
	kActorFaceEventAnim = 1,
	kActorFaceEventBlink = 2,
	kActorFaceEventMouthShape = 3,
	kActorFaceEventGlance = 4,
	kHeadTurnEventTurn = 5,
	kActorFaceEventLookAtOffset = 6,
	kHeadTurnEventLookAt = 7,
	kActorFaceEventLookAt = 8,
	kHeadTurnEventLookAngle = 8
};

class ActorFaceEvent {
public:
	static const int kNotifyCodeBase = 0x1000;

	explicit ActorFaceEvent(int32 type);
	virtual ~ActorFaceEvent();

	virtual int32 updateTime(int32 time);

	int32 getType() const { return _type; }
	int getNotifyCode() const { return _notifyCode; }

protected:
	int32 _type;
	int _notifyCode;
};

} // End of namespace Gk3

#endif // GK3_GAME_ACTOR_FACE_EVENT_H

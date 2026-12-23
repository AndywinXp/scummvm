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

#ifndef GK3_GAME_ACTOR_LOOKIT_H
#define GK3_GAME_ACTOR_LOOKIT_H

#include "common/scummsys.h"

#include "gk3/game/event_queue.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class Actor;
class ClassInfo;
class LookTarget;

class ActorLookit : public EventQueue {
public:
	ActorLookit();
	~ActorLookit() override;

	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

	void onNotifyTarget(int code) override;
	void updateTime(uint32 time) override;
	void onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) override;
	void onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) override;
	void startEvent(const RefPtr<ActorFaceEvent> &event) override;

	void setActor(Actor *actor);
	void lookAt(int eyesMode, int headMode, int bodyMode, const RefPtr<LookTarget> &target, int duration, int priority);
	void cancelLookAt();
	void setTimeout(int duration);
	void cancelLookEvent(const RefPtr<ActorFaceEvent> &event, int mode);

	bool isTimeoutActive() const { return _timeoutActive; }

private:
	Actor *_actor;
	bool _timeoutActive;
	int32 _timeoutDuration;
	int32 _timeoutDeadline;
};

} // End of namespace Gk3

#endif // GK3_GAME_ACTOR_LOOKIT_H

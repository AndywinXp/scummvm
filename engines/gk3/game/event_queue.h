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

#ifndef GK3_GAME_EVENT_QUEUE_H
#define GK3_GAME_EVENT_QUEUE_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/notify_targets.h"
#include "gk3/game/actor_face_events.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

struct EventQueueEntry {
	EventQueueEntry() : priority(0), deadline(0) {
		notify[0] = 0;
		notify[1] = 0;
	}

	RefPtr<ActorFaceEvent> event;
	int priority;
	int deadline;
	int notify[2];
};

class EventQueue : public GNotifyTarget {
public:
	EventQueue();
	~EventQueue() override;

	void onNotifyTarget(int code) override;

	virtual int queueEvent(const RefPtr<ActorFaceEvent> &event, int priority, int deadline, int notifyTarget, int notifyCode);
	virtual void queueIdleEvent(int duration, int deadline, const Notify *notify);
	virtual void stopIdleEvent();
	virtual int stopAll(int mode, const Notify *notify);
	virtual bool stop(int mode, const Notify *notify);
	virtual void clear();
	virtual void skipCurrent();
	virtual void updateTime(uint32 time);
	virtual void onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) = 0;
	virtual void onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) = 0;
	virtual void startEvent(const RefPtr<ActorFaceEvent> &event) = 0;

	RefPtr<ActorFaceEvent> getCurrentOrNextEvent();
	RefPtr<ActorFaceEvent> getFirstQueuedEvent();
	bool isNoPriorityEventWaiting();
	bool hasEvents();
	void advance();
	bool containsEvent(int eventType);
	void startEventOrAdvance(const RefPtr<ActorFaceEvent> &event);

protected:
	Common::Array<EventQueueEntry> _entries;
	EventQueueEntry _current;
	uint32 _maxQueued;
};

} // End of namespace Gk3

#endif // GK3_GAME_EVENT_QUEUE_H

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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/game/actor_face_eyes_event.h"
#include "gk3/game/event_queue.h"

namespace Gk3 {

EventQueue::EventQueue() : GNotifyTarget(), _maxQueued(2) {
}

EventQueue::~EventQueue() {
}

void EventQueue::onNotifyTarget(int code) {
	RefPtr<ActorFaceEvent> current = getCurrentOrNextEvent();
	if (current.get() && current->getNotifyCode() == code && current->getType() == -1)
		advance();
}

RefPtr<ActorFaceEvent> EventQueue::getCurrentOrNextEvent() {
	if (_current.event.get())
		return _current.event;

	return getFirstQueuedEvent();
}

RefPtr<ActorFaceEvent> EventQueue::getFirstQueuedEvent() {
	if (_entries.empty())
		return RefPtr<ActorFaceEvent>();

	return _entries[0].event;
}

bool EventQueue::isNoPriorityEventWaiting() {
	if (_current.event.get() && !_entries.empty() && _entries[0].priority)
		return false;

	return true;
}

int EventQueue::queueEvent(const RefPtr<ActorFaceEvent> &event, int priority, int deadline, int notifyTarget, int notifyCode) {
	int result = 0;
	bool startNeeded = false;
	EventQueueEntry saved;
	EventQueueEntry entry;

	if (notifyTarget)
		priority = 2;

	entry.event = event;
	entry.priority = priority;
	entry.deadline = deadline;
	entry.notify[0] = notifyTarget;
	entry.notify[1] = notifyCode;

	bool placed = false;

	for (uint32 i = 0; i < _entries.size(); i++) {
		if (priority >= _entries[i].priority) {
			if (i == 0) {
				startNeeded = true;
				saved = _entries[i];
				result = 1;
			} else {
				result = 2;
			}

			if (priority == _entries[i].priority) {
				_entries[i] = entry;
			} else {
				_entries.insert_at(i, entry);

				while (_entries.size() > _maxQueued)
					_entries.pop_back();
			}

			placed = true;
			break;
		}
	}

	if (!placed) {
		if (_entries.size() < _maxQueued) {
			_entries.push_back(entry);

			if (_entries.size() == 1)
				startNeeded = true;
		}
	}

	if (_current.event.get()) {
		if (_current.deadline < deadline) {
			int previousDeadline = _current.deadline;
			RefPtr<ActorFaceEvent> current = _current.event;

			_current.deadline = deadline;
			onSlot11(current, previousDeadline, deadline);
		}
	} else if (saved.event.get()) {
		_current = saved;
		if (_current.deadline < deadline)
			_current.deadline = deadline;

		RefPtr<ActorFaceEvent> current = _current.event;

		onSlot10(current, _current.deadline);
	} else if (startNeeded) {
		startEventOrAdvance(event);
	}

	return result;
}

void EventQueue::queueIdleEvent(int duration, int deadline, const Notify *notify) {
	RefPtr<ActorFaceEvent> current = getCurrentOrNextEvent();
	if (!current.get() || current->getType() != -1) {
		ActorFaceEyesEvent *idle = new ActorFaceEyesEvent(-1);
		RefPtr<ActorFaceEvent> event(idle);
		Notify idleNotify(getHandle(), idle->getNotifyCode());

		idle->setEndTime(0);
		idle->setDuration(duration);
		idle->setNotify(&idleNotify);

		int notifyTarget = 0;
		int notifyCode = 0;

		if (notify) {
			notifyTarget = notify->getTarget();
			notifyCode = notify->getCode();
		}

		queueEvent(event, 2, deadline, notifyTarget, notifyCode);
	}
}

void EventQueue::stopIdleEvent() {
	RefPtr<ActorFaceEvent> current = getCurrentOrNextEvent();
	if (current.get() && current->getType() == -1)
		advance();
}

int EventQueue::stopAll(int mode, const Notify *notify) {
	if (_entries.size() > 1)
		_entries.erase(_entries.begin() + 1, _entries.end());

	return stop(mode, notify);
}

bool EventQueue::stop(int mode, const Notify *notify) {
	bool result = true;

	if (hasEvents()) {
		int priority = 2;
		int notifyTarget = 0;
		int notifyCode = 0;

		result = mode == 2;

		if (notify) {
			notifyTarget = notify->getTarget();
			notifyCode = notify->getCode();
		}

		if (!_entries.empty())
			priority = _entries[0].priority;

		queueEvent(RefPtr<ActorFaceEvent>(), priority, mode, notifyTarget, notifyCode);
	} else if (notify) {
		g_engine->postNotify(notify);
	}

	return result;
}

bool EventQueue::hasEvents() {
	return _current.event.get() || !_entries.empty();
}

void EventQueue::clear() {
	if (_entries.size() > 1)
		_entries.erase(_entries.begin() + 1, _entries.end());

	skipCurrent();
}

void EventQueue::skipCurrent() {
	if (hasEvents())
		advance();
}

void EventQueue::updateTime(uint32 time) {
	if (hasEvents()) {
		RefPtr<ActorFaceEvent> current = getCurrentOrNextEvent();
		if (current.get())
			current->updateTime(time);
		else
			warning("EventQueue::updateTime(): the next entry has no event");
	}
}

void EventQueue::advance() {
	const EventQueueEntry *source = &_current;

	if (!_current.event.get()) {
		if (_entries.empty()) {
			warning("EventQueue::advance(): no event to advance");
			return;
		}

		source = &_entries[0];
	}

	Notify notify(source->notify[0], source->notify[1]);

	g_engine->postNotify(&notify);

	if (_current.event.get())
		_current.event.reset();
	else
		_entries.erase(_entries.begin());

	if (!_entries.empty()) {
		RefPtr<ActorFaceEvent> first = _entries[0].event;

		startEventOrAdvance(first);
	}
}

bool EventQueue::containsEvent(int eventType) {
	if (_current.event.get() && _current.event->getType() == eventType)
		return true;

	for (uint32 i = 0; i < _entries.size(); i++) {
		if (_entries[i].event.get() && _entries[i].event->getType() == eventType)
			return true;
	}

	return false;
}

void EventQueue::startEventOrAdvance(const RefPtr<ActorFaceEvent> &event) {
	if (event.get()) {
		RefPtr<ActorFaceEvent> copy = event;

		startEvent(copy);
	} else {
		advance();
	}
}

} // End of namespace Gk3

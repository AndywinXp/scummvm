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

#ifndef GK3_EVENTS_GAME_PROGRESS_EVENT_H
#define GK3_EVENTS_GAME_PROGRESS_EVENT_H

#include "gk3/events/interface_event.h"

namespace Gk3 {

class GameProgressEvent : public InterfaceEvent {
public:
	explicit GameProgressEvent(int value) : InterfaceEvent(0x40C, 6), _value(value) {}
	~GameProgressEvent() override;

	static RefPtr<InterfaceEvent> create(int value);

	int getValue() const { return _value; }

private:
	int _value;
};

} // End of namespace Gk3

#endif // GK3_EVENTS_GAME_PROGRESS_EVENT_H

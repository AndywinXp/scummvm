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

#ifndef GK3_EVENTS_SETTING_REQUEST_EVENT_H
#define GK3_EVENTS_SETTING_REQUEST_EVENT_H

#include "gk3/events/interface_event.h"

namespace Gk3 {

class SettingRequestEvent : public InterfaceEvent {
public:
	SettingRequestEvent(int kind, char value) : InterfaceEvent(1030, 4), _kind(kind), _tag(0), _charValue(value), _intValue(0) {}
	SettingRequestEvent(int kind, int tag, int value) : InterfaceEvent(1030, 4), _kind(kind), _tag(tag), _charValue(0), _intValue(value) {}
	~SettingRequestEvent() override;

	static RefPtr<InterfaceEvent> makeTag0(int kind, char value);
	static RefPtr<InterfaceEvent> makeTag1(int kind, int value);
	static RefPtr<InterfaceEvent> makeTag2(int kind, int value);

	int getKind() const { return _kind; }
	int getTag() const { return _tag; }
	void *getValuePointer() { return _tag == 0 ? static_cast<void *>(&_charValue) : static_cast<void *>(&_intValue); }

private:
	int _kind;
	int _tag;
	char _charValue;
	int _intValue;
};

} // End of namespace Gk3

#endif // GK3_EVENTS_SETTING_REQUEST_EVENT_H

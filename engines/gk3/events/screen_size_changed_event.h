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

#ifndef GK3_EVENTS_SCREEN_SIZE_CHANGED_EVENT_H
#define GK3_EVENTS_SCREEN_SIZE_CHANGED_EVENT_H

#include "gk3/events/interface_event.h"
#include "gk3/events/screen_size_changed_data.h"

namespace Gk3 {

class ScreenSizeChangedEvent : public InterfaceEvent {
public:
	ScreenSizeChangedEvent(int32 width, int32 height) : InterfaceEvent(1129, 7), _data(width, height) {}
	~ScreenSizeChangedEvent() override;

	static RefPtr<InterfaceEvent> create(int32 width, int32 height);

	const Point *getSize() const { return &_data.size; }
	const Rect *getDesignRect() const { return &_data.designRect; }
	const Rect *getScreenRect() const { return &_data.screenRect; }

private:
	ScreenSizeChangedData _data;
};

} // End of namespace Gk3

#endif // GK3_EVENTS_SCREEN_SIZE_CHANGED_EVENT_H

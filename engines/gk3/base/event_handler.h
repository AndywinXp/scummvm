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

#ifndef GK3_BASE_EVENT_HANDLER_H
#define GK3_BASE_EVENT_HANDLER_H

#include "gk3/base/broadcast_target.h"

namespace Gk3 {

class Point;

class EventHandler : public BroadcastTarget {
public:
	EventHandler();
	explicit EventHandler(int dynamicCtor);
	~EventHandler() override;

	virtual int onLeftDown(const Point *point);
	virtual int onMiddleDown(const Point *point);
	virtual int onRightDown(const Point *point);
	virtual int onMouseMove(const Point *point);
	virtual int onLeftUp(const Point *point);
	virtual int onMiddleUp(const Point *point);
	virtual int onRightUp(const Point *point);
	virtual int pollKeys();
	virtual int onKeyDown(int key, int modifiers);
	virtual int onKeyUp(int key, int modifiers);
	virtual int onChar(int key, int modifiers);
	virtual int onLeftClick(const Point *point, int buttons);
	virtual int onRightClick(const Point *point, int buttons);
	virtual int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons);
	virtual int onDragBegin(const Point *point, const Point *delta, int buttons);
	virtual int onDrag(const Point *point, const Point *delta, int buttons);
	virtual int onDragEnd(const Point *point, int buttons);

	void unregisterRtti();
	static ClassInfo *initClassInfo();
};

} // End of namespace Gk3

#endif // GK3_BASE_EVENT_HANDLER_H

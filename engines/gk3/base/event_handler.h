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

class EventHandler : public BroadcastTarget {
public:
	EventHandler();
	explicit EventHandler(int dynamicCtor);
	~EventHandler() override;

	virtual int onLeftDown(const int *point);
	virtual int onMiddleDown(const int *point);
	virtual int onRightDown(const int *point);
	virtual int onMouseMove(const int *point);
	virtual int onLeftUp(const int *point);
	virtual int onMiddleUp(const int *point);
	virtual int onRightUp(const int *point);
	virtual int pollKeys();
	virtual int onKeyDown(int key, int modifiers);
	virtual int onKeyUp(int key, int modifiers);
	virtual int onChar(int key, int modifiers);
	virtual int onLeftClick(const int *point, int buttons);
	virtual int onRightClick(const int *point, int buttons);
	virtual int onMouseMoveWithButtons(const int *point, const int *delta, int buttons);
	virtual int onDragBegin(const int *point, const int *delta, int buttons);
	virtual int onDrag(const int *point, const int *delta, int buttons);
	virtual int onDragEnd(const int *point, int buttons);

	void unregisterRtti();
	static ClassInfo *initClassInfo();
};

} // End of namespace Gk3

#endif // GK3_BASE_EVENT_HANDLER_H

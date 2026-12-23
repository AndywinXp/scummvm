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

#ifndef GK3_INTERFACE_MOUSE_TRAP_H
#define GK3_INTERFACE_MOUSE_TRAP_H

#include "gk3/interface/control.h"

namespace Gk3 {

class ClassInfo;
class GNotifyTarget;
class Persist;

class MouseTrap : public Control {
public:
	MouseTrap(GNotifyTarget *target, const Point *position, const Point *size, Control *ignore, int trapKeys);
	explicit MouseTrap(int dynamicCtor);
	~MouseTrap() override;

	void invalidate() override;
	int onLeftDown(const Point *point) override;
	int onMiddleDown(const Point *point) override;
	int onRightDown(const Point *point) override;
	int onMouseMove(const Point *point) override;
	int onLeftUp(const Point *point) override;
	int onMiddleUp(const Point *point) override;
	int onRightUp(const Point *point) override;
	int pollKeys() override;
	int onKeyDown(int key, int modifiers) override;
	int onKeyUp(int key, int modifiers) override;
	int onChar(int key, int modifiers) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onRightClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(MouseTrap *object, Persist *persist, int version);
	static MouseTrap *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

private:
	void sendTrapNotify();
	bool isInIgnoredControl(const Point *point);

	Control *_ignore;
	GNotifyTarget *_target;
	int _trapKeys;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_MOUSE_TRAP_H

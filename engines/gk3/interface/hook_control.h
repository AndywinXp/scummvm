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

#ifndef GK3_INTERFACE_HOOK_CONTROL_H
#define GK3_INTERFACE_HOOK_CONTROL_H

#include "gk3/interface/sprite_control.h"

namespace Gk3 {

class ClassInfo;

class HookControl : public SpriteControl {
public:
	explicit HookControl(const Rect *rect);
	explicit HookControl(int dynamicCtor);
	~HookControl() override;

	void dispatchEvent(const RefPtr<InterfaceEvent> &event) override;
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
	void releaseResources() override;
	Control *getControlAt(const Point *point) override;
	bool containsPoint(const Point *point) override;
	void invalidate() override;
	void draw(int surface, const RectList *clip) override;
	void moveTo(const Point *position) override;
	CursorSpec *getCursorAt(const Point *point) override;
	ToolTipSpec *getToolTipAt(const Point *point) override;

	void setHook(Control *hook, bool syncState);
	void clearHook();
	Control *getHook() const { return _hook; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(HookControl *object, Persist *persist, int version);
	static HookControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

protected:
	Control *_hook;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_HOOK_CONTROL_H

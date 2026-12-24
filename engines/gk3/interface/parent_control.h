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

#ifndef GK3_INTERFACE_PARENT_CONTROL_H
#define GK3_INTERFACE_PARENT_CONTROL_H

#include "gk3/base/notify_targets.h"
#include "gk3/base/ptr_containers.h"
#include "gk3/interface/hook_controls.h"

namespace Gk3 {

class ControlList : public SafePtrList {
public:
	explicit ControlList(int32 growBy) : SafePtrList(growBy) {}
	~ControlList() override;
};

class ParentControl : public SpriteControl {
public:
	typedef void (BroadcastTarget::*DispatchEventFunction)(const RefPtr<InterfaceEvent> &event);
	typedef int (EventHandler::*PointEventFunction)(const Point *point);
	typedef int (EventHandler::*PointButtonsEventFunction)(const Point *point, int buttons);
	typedef int (EventHandler::*PointDeltaButtonsEventFunction)(const Point *point, const Point *delta, int buttons);
	typedef int (EventHandler::*PollKeysFunction)();
	typedef int (EventHandler::*KeyEventFunction)(int key, int modifiers);

	ParentControl();
	explicit ParentControl(const Rect *rect);
	ParentControl(const Point *position, int sprite);
	ParentControl(const ParentControl &other);
	explicit ParentControl(int dynamicCtor);
	~ParentControl() override;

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
	void acquireResources() override;
	void releaseResources() override;
	Control *getControlAt(const Point *point) override;
	bool containsPoint(const Point *point) override;
	void invalidate() override;
	void draw(int surface, const RectList *clip) override;
	void moveTo(const Point *position) override;
	CursorSpec *getCursorAt(const Point *point) override;
	ToolTipSpec *getToolTipAt(const Point *point) override;

	virtual void moveChildrenBy(int32 deltaX, int32 deltaY);
	virtual void moveChildrenTo(const Point *position);

	void addChildFirst(Control *child, bool syncState);
	void addChildLast(Control *child, bool syncState);
	void addChildAfter(Control *reference, Control *child, bool syncState);
	void addChildBefore(Control *reference, Control *child, bool syncState);
	void removeChild(Control *child);
	void addEventHandlerFirst(EventHandler *handler, bool syncState);
	void addBroadcastTargetFirst(BroadcastTarget *target, bool syncState);
	void addBroadcastTargetLast(BroadcastTarget *target, bool syncState);
	void removeBroadcastTarget(BroadcastTarget *target);
	void fitToChildren(bool visibleOnly);
	void syncEnabledState(BroadcastTarget *target);
	void forwardToAll(const RefPtr<InterfaceEvent> &event, DispatchEventFunction function);
	int forwardPointEvent(const Point *point, PointEventFunction function);
	int forwardPointButtonsEvent(const Point *point, int buttons, PointButtonsEventFunction function);
	int forwardPointDeltaButtonsEvent(const Point *point, const Point *delta, int buttons, PointDeltaButtonsEventFunction function);
	int forwardPollKeys(PollKeysFunction function);
	int forwardKeyEvent(int key, int modifiers, KeyEventFunction function);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ParentControl *object, Persist *persist, int version);
	static ParentControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	ControlList _childControls;
	EventHandlerList _eventHandlers;
	BroadcastTargetList _broadcastTargets;
	bool _sparseRects;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_PARENT_CONTROL_H

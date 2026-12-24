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
#include "gk3/events/events.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/parent_control.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ParentControl::ParentControl() : SpriteControl(), _childControls(5), _eventHandlers(5), _broadcastTargets(5), _sparseRects(false) {
	ClassInfo::registerObject("ParentControl", this);
}

ParentControl::ParentControl(const Rect *rect) : SpriteControl(rect), _childControls(5), _eventHandlers(5), _broadcastTargets(5), _sparseRects(false) {
	ClassInfo::registerObject("ParentControl", this);
}

ParentControl::ParentControl(const Point *position, int sprite) : SpriteControl(position, sprite), _childControls(5), _eventHandlers(5), _broadcastTargets(5), _sparseRects(false) {
	ClassInfo::registerObject("ParentControl", this);
}

ParentControl::ParentControl(const ParentControl &other) : SpriteControl(other), _childControls(5), _eventHandlers(5), _broadcastTargets(5), _sparseRects(other._sparseRects) {
	ClassInfo::registerObject("ParentControl", this);
}

ParentControl::ParentControl(int dynamicCtor) : SpriteControl(dynamicCtor), _childControls(5), _eventHandlers(5), _broadcastTargets(5), _sparseRects(false) {
	ClassInfo::registerObject("ParentControl", this);
}

ParentControl::~ParentControl() {
	ClassInfo::unregisterObject("ParentControl", this);
}

ClassInfo *ParentControl::initClassInfo() {
	static const char *const parents[] = {"SpriteControl"};

	return new ClassInfo("ParentControl", 1, 196, 500, reinterpret_cast<CreateInstanceFunction>(&ParentControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&ParentControl::serializeFieldsCallback), nullptr, 1, parents);
}

void *ParentControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ParentControl", kInstanceKindHeap);
}

void ParentControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ParentControl *ParentControl::createInstance() {
	return new ParentControl(0);
}

void ParentControl::serializeFieldsCallback(ParentControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ParentControl::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	SafePtrListIterator childIterator(&_childControls);
	SafePtrListIterator handlerIterator(&_eventHandlers);
	SafePtrListIterator targetIterator(&_broadcastTargets);

	persist->persistControlList("mChildControls", &_childControls, false);
	persist->persistEventHandlerList("mEventHandlers", &_eventHandlers, false);
	persist->persistBroadcastTargetList("mBroadcastTargets", &_broadcastTargets, false);
	Persist::persistBool(persist, "mSparseRects", &_sparseRects, &defaultFalse);
}

void ParentControl::dispatchEvent(const RefPtr<InterfaceEvent> &event) {
	BroadcastTarget::dispatchEvent(event);
	forwardToAll(event, &BroadcastTarget::dispatchEvent);
}

int ParentControl::onLeftDown(const Point *point) {
	return forwardPointEvent(point, &EventHandler::onLeftDown);
}

int ParentControl::onMiddleDown(const Point *point) {
	return forwardPointEvent(point, &EventHandler::onMiddleDown);
}

int ParentControl::onRightDown(const Point *point) {
	return forwardPointEvent(point, &EventHandler::onRightDown);
}

int ParentControl::onMouseMove(const Point *point) {
	return forwardPointEvent(point, &EventHandler::onMouseMove);
}

int ParentControl::onLeftUp(const Point *point) {
	return forwardPointEvent(point, &EventHandler::onLeftUp);
}

int ParentControl::onMiddleUp(const Point *point) {
	return forwardPointEvent(point, &EventHandler::onMiddleUp);
}

int ParentControl::onRightUp(const Point *point) {
	return forwardPointEvent(point, &EventHandler::onRightUp);
}

int ParentControl::pollKeys() {
	return forwardPollKeys(&EventHandler::pollKeys);
}

int ParentControl::onKeyDown(int key, int modifiers) {
	return forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);
}

int ParentControl::onKeyUp(int key, int modifiers) {
	return forwardKeyEvent(key, modifiers, &EventHandler::onKeyUp);
}

int ParentControl::onChar(int key, int modifiers) {
	return forwardKeyEvent(key, modifiers, &EventHandler::onChar);
}

int ParentControl::onLeftClick(const Point *point, int buttons) {
	return forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
}

int ParentControl::onRightClick(const Point *point, int buttons) {
	return forwardPointButtonsEvent(point, buttons, &EventHandler::onRightClick);
}

int ParentControl::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	return forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onMouseMoveWithButtons);
}

int ParentControl::onDragBegin(const Point *point, const Point *delta, int buttons) {
	return forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin);
}

int ParentControl::onDrag(const Point *point, const Point *delta, int buttons) {
	return forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag);
}

int ParentControl::onDragEnd(const Point *point, int buttons) {
	return forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd);
}

void ParentControl::addChildFirst(Control *child, bool syncState) {
	if (syncState)
		syncEnabledState(child);

	_childControls.insertFrontSafe(child);

	if (_visible && child->_visible) {
		InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

		child->invalidate();
		interfaceMgr->_lastToolTip = nullptr;
		interfaceMgr->_cursorDirty = true;
		interfaceMgr->_toolTipDirty = true;
	}
}

void ParentControl::addChildLast(Control *child, bool syncState) {
	if (syncState)
		syncEnabledState(child);

	_childControls.appendSafe(child);

	if (_visible && child->_visible) {
		InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

		child->invalidate();
		interfaceMgr->_lastToolTip = nullptr;
		interfaceMgr->_cursorDirty = true;
		interfaceMgr->_toolTipDirty = true;
	}
}

void ParentControl::addChildAfter(Control *reference, Control *child, bool syncState) {
	if (syncState)
		syncEnabledState(child);

	_childControls.insertAfterSafe(reference, child);

	if (_visible && child->_visible) {
		InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

		child->invalidate();
		interfaceMgr->_lastToolTip = nullptr;
		interfaceMgr->_cursorDirty = true;
		interfaceMgr->_toolTipDirty = true;
	}
}

void ParentControl::addChildBefore(Control *reference, Control *child, bool syncState) {
	if (syncState)
		syncEnabledState(child);

	_childControls.insertBeforeSafe(reference, child);

	if (_visible && child->_visible) {
		InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

		child->invalidate();
		interfaceMgr->_lastToolTip = nullptr;
		interfaceMgr->_cursorDirty = true;
		interfaceMgr->_toolTipDirty = true;
	}
}

void ParentControl::removeChild(Control *child) {
	child->invalidate();

	if (_childControls.getLockCount() <= 0)
		_childControls.remove(child);
	else
		_childControls.removeSafe(child);

	if (_visible && child->_visible) {
		InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

		child->invalidate();
		interfaceMgr->_lastToolTip = nullptr;
		interfaceMgr->_cursorDirty = true;
		interfaceMgr->_toolTipDirty = true;
	}
}

void ParentControl::addEventHandlerFirst(EventHandler *handler, bool syncState) {
	if (syncState)
		syncEnabledState(handler);

	_eventHandlers.insertFrontSafe(handler);
}

void ParentControl::addBroadcastTargetFirst(BroadcastTarget *target, bool syncState) {
	if (syncState)
		syncEnabledState(target);

	_broadcastTargets.insertFrontSafe(target);
}

void ParentControl::addBroadcastTargetLast(BroadcastTarget *target, bool syncState) {
	if (syncState)
		syncEnabledState(target);

	_broadcastTargets.appendSafe(target);
}

void ParentControl::removeBroadcastTarget(BroadcastTarget *target) {
	if (_broadcastTargets.getLockCount() <= 0)
		_broadcastTargets.remove(target);
	else
		_broadcastTargets.removeSafe(target);
}

void ParentControl::syncEnabledState(BroadcastTarget *target) {
	if (!target) {
		warning("ParentControl::syncEnabledState(): null target");
		return;
	}

	if (_isActive)
		target->enable();
	else
		target->disable();
}

void ParentControl::acquireResources() {
	SpriteControl::acquireResources();

	SafePtrListIterator iterator(&_childControls);
	void **items = _childControls.getItems();
	int32 count = _childControls.getCount();
	for (int32 i = 0; i < count; i++) {
		if (items[i])
			static_cast<Control *>(items[i])->acquireResources();
	}
}

void ParentControl::releaseResources() {
	if (_sprite)
		g_engine->unloadSpriteIfUnused(_sprite);

	SafePtrListIterator iterator(&_childControls);
	void **items = _childControls.getItems();
	int32 count = _childControls.getCount();
	for (int32 i = 0; i < count; i++) {
		if (items[i])
			static_cast<Control *>(items[i])->releaseResources();
	}
}

Control *ParentControl::getControlAt(const Point *point) {
	Control *result = nullptr;

	if (containsPoint(point))
		result = this;

	if (result || _sparseRects) {
		SafePtrListIterator iterator(&_childControls);
		void **items = _childControls.getItems();
		int32 count = _childControls.getCount();
		for (int32 i = 0; i < count; i++) {
			if (items[i]) {
				Control *found = static_cast<Control *>(items[i])->getControlAt(point);
				if (found) {
					result = found;
					break;
				}
			}
		}
	}

	return result;
}

bool ParentControl::containsPoint(const Point *point) {
	bool result = Control::containsPoint(point);
	if (!result && _sparseRects && _visible) {
		SafePtrListIterator iterator(&_childControls);
		void **items = _childControls.getItems();
		int32 count = _childControls.getCount();
		for (int32 i = 0; i < count; i++) {
			if (items[i] && static_cast<Control *>(items[i])->containsPoint(point)) {
				result = true;
				break;
			}
		}
	}

	return result;
}

void ParentControl::invalidate() {
	Control::invalidate();

	if (_sparseRects && _visible) {
		SafePtrListIterator iterator(&_childControls);
		void **items = _childControls.getItems();
		int32 count = _childControls.getCount();
		for (int32 i = 0; i < count; i++) {
			if (items[i])
				static_cast<Control *>(items[i])->invalidate();
		}
	}
}

void ParentControl::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	SpriteControl::draw(surface, clip);

	SafePtrListIterator iterator(&_childControls);
	void **items = _childControls.getItems();
	int32 count = _childControls.getCount();
	for (int32 i = count - 1; i >= 0; i--) {
		if (items[i])
			static_cast<Control *>(items[i])->draw(surface, clip);
	}
}

void ParentControl::moveTo(const Point *position) {
	moveChildrenTo(position);
	setPosition(position);
}

void ParentControl::moveChildrenBy(int32 deltaX, int32 deltaY) {
	if (deltaX || deltaY) {
		Point position(_rect.left + deltaX, deltaY + _rect.top);

		moveChildrenTo(&position);
	}
}

void ParentControl::moveChildrenTo(const Point *position) {
	int32 deltaY = position->y - _rect.top;
	int32 deltaX = position->x - _rect.left;
	SafePtrListIterator iterator(&_childControls);
	void **items = _childControls.getItems();
	int32 count = _childControls.getCount();
	for (int32 i = 0; i < count; i++) {
		if (items[i]) {
			Control *child = static_cast<Control *>(items[i]);
			bool savedAutoInvalidate = child->_autoInvalidate;

			if (!_visible || !_autoInvalidate)
				child->_autoInvalidate = false;

			child->moveBy(deltaX, deltaY);
			child->_autoInvalidate = savedAutoInvalidate;
		}
	}
}

CursorSpec *ParentControl::getCursorAt(const Point *point) {
	CursorSpec *result = nullptr;
	bool search = containsPoint(point);
	if (search) {
		SafePtrListIterator iterator(&_childControls);
		void **items = _childControls.getItems();
		int32 count = _childControls.getCount();
		for (int32 i = 0; i < count; i++) {
			if (items[i]) {
				Control *child = static_cast<Control *>(items[i]);

				result = child->_visible ? child->getCursorAt(point) : nullptr;
				if (result)
					break;
			}
		}
	}

	if (!search || !result) {
		if (Control::containsPoint(point)) {
			if (containsPoint(point))
				return _cursor;

			return nullptr;
		}
	}

	return result;
}

ToolTipSpec *ParentControl::getToolTipAt(const Point *point) {
	ToolTipSpec *result = nullptr;
	bool search = containsPoint(point);
	if (search) {
		SafePtrListIterator iterator(&_childControls);
		void **items = _childControls.getItems();
		int32 count = _childControls.getCount();
		for (int32 i = 0; i < count; i++) {
			if (items[i]) {
				Control *child = static_cast<Control *>(items[i]);

				result = child->_visible ? child->getToolTipAt(point) : nullptr;
				if (result)
					break;
			}
		}
	}

	if (!search || !result) {
		if (Control::containsPoint(point)) {
			if (containsPoint(point))
				return _toolTip;

			return nullptr;
		}
	}

	return result;
}

void ParentControl::fitToChildren(bool visibleOnly) {
	bool found = false;
	bool first = true;
	Rect united;
	SafePtrListIterator iterator(&_childControls);
	void **items = _childControls.getItems();
	int32 count = _childControls.getCount();
	for (int32 i = 0; i < count; i++) {
		Control *child = static_cast<Control *>(items[i]);
		if (child && (!visibleOnly || child->_visible)) {
			Rect childRect = child->_rect;
			if (childRect.left != defaultHotSpotRect.left || childRect.top != defaultHotSpotRect.top || childRect.right != defaultHotSpotRect.right || childRect.bottom != defaultHotSpotRect.bottom) {
				if (first) {
					united = childRect;
					first = false;
				} else {
					Rect previous = united;

					united.unite(&previous, &childRect);
				}

				found = true;
			}
		}
	}

	if (count > 0 && found)
		setRect(&united);
}

void ParentControl::forwardToAll(const RefPtr<InterfaceEvent> &event, DispatchEventFunction function) {
	{
		SafePtrListIterator iterator(&_childControls);
		void **items = _childControls.getItems();
		int32 count = _childControls.getCount();
		for (int32 i = 0; i < count; i++) {
			if (items[i])
				(static_cast<Control *>(items[i])->*function)(event);
		}
	}

	{
		SafePtrListIterator iterator(&_eventHandlers);
		void **items = _eventHandlers.getItems();
		int32 count = _eventHandlers.getCount();
		for (int32 i = 0; i < count; i++) {
			if (items[i])
				(static_cast<EventHandler *>(items[i])->*function)(event);
		}
	}

	{
		SafePtrListIterator iterator(&_broadcastTargets);
		void **items = _broadcastTargets.getItems();
		int32 count = _broadcastTargets.getCount();
		for (int32 i = 0; i < count; i++) {
			if (items[i])
				(static_cast<BroadcastTarget *>(items[i])->*function)(event);
		}
	}
}

int ParentControl::forwardPointEvent(const Point *point, PointEventFunction function) {
	if (!containsPoint(point))
		return 0;

	{
		SafePtrListIterator iterator(&_childControls);
		void **items = _childControls.getItems();
		int32 count = _childControls.getCount();
		for (int32 i = 0; i < count; i++) {
			if (items[i]) {
				Control *child = static_cast<Control *>(items[i]);
				if (child->containsPoint(point) && (child->*function)(point))
					return 1;
			}
		}
	}

	SafePtrListIterator iterator(&_eventHandlers);
	void **items = _eventHandlers.getItems();
	int32 count = _eventHandlers.getCount();
	for (int32 i = 0; i < count; i++) {
		if (items[i] && (static_cast<EventHandler *>(items[i])->*function)(point))
			return 1;
	}

	return 0;
}

int ParentControl::forwardPointButtonsEvent(const Point *point, int buttons, PointButtonsEventFunction function) {
	if (!containsPoint(point))
		return 0;

	{
		SafePtrListIterator iterator(&_childControls);
		void **items = _childControls.getItems();
		int32 count = _childControls.getCount();
		for (int32 i = 0; i < count; i++) {
			if (items[i]) {
				Control *child = static_cast<Control *>(items[i]);
				if (child->containsPoint(point) && (child->*function)(point, buttons))
					return 1;
			}
		}
	}

	SafePtrListIterator iterator(&_eventHandlers);
	void **items = _eventHandlers.getItems();
	int32 count = _eventHandlers.getCount();
	for (int32 i = 0; i < count; i++) {
		if (items[i] && (static_cast<EventHandler *>(items[i])->*function)(point, buttons))
			return 1;
	}

	return 0;
}

int ParentControl::forwardPointDeltaButtonsEvent(const Point *point, const Point *delta, int buttons, PointDeltaButtonsEventFunction function) {
	if (!containsPoint(point))
		return 0;

	{
		SafePtrListIterator iterator(&_childControls);
		void **items = _childControls.getItems();
		int32 count = _childControls.getCount();
		for (int32 i = 0; i < count; i++) {
			if (items[i]) {
				Control *child = static_cast<Control *>(items[i]);
				if (child->containsPoint(point) && (child->*function)(point, delta, buttons))
					return 1;
			}
		}
	}

	SafePtrListIterator iterator(&_eventHandlers);
	void **items = _eventHandlers.getItems();
	int32 count = _eventHandlers.getCount();
	for (int32 i = 0; i < count; i++) {
		if (items[i] && (static_cast<EventHandler *>(items[i])->*function)(point, delta, buttons))
			return 1;
	}

	return 0;
}

int ParentControl::forwardPollKeys(PollKeysFunction function) {
	{
		SafePtrListIterator iterator(&_childControls);
		void **items = _childControls.getItems();
		int32 count = _childControls.getCount();
		for (int32 i = 0; i < count; i++) {
			if (items[i] && (static_cast<Control *>(items[i])->*function)())
				return 1;
		}
	}

	SafePtrListIterator iterator(&_eventHandlers);
	void **items = _eventHandlers.getItems();
	int32 count = _eventHandlers.getCount();
	for (int32 i = 0; i < count; i++) {
		if (items[i] && (static_cast<EventHandler *>(items[i])->*function)())
			return 1;
	}

	return 0;
}

int ParentControl::forwardKeyEvent(int key, int modifiers, KeyEventFunction function) {
	{
		SafePtrListIterator iterator(&_childControls);
		void **items = _childControls.getItems();
		int32 count = _childControls.getCount();
		for (int32 i = 0; i < count; i++) {
			if (items[i] && (static_cast<Control *>(items[i])->*function)(key, modifiers))
				return 1;
		}
	}

	SafePtrListIterator iterator(&_eventHandlers);
	void **items = _eventHandlers.getItems();
	int32 count = _eventHandlers.getCount();
	for (int32 i = 0; i < count; i++) {
		if (items[i] && (static_cast<EventHandler *>(items[i])->*function)(key, modifiers))
			return 1;
	}

	return 0;
}

} // End of namespace Gk3

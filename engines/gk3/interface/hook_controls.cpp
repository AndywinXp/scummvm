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
#include "gk3/interface/app.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

HookControl::HookControl(const Rect *rect) : SpriteControl(rect), _hook(nullptr) {
	ClassInfo::registerObject("HookControl", this);
}

HookControl::HookControl(int dynamicCtor) : SpriteControl(dynamicCtor), _hook(nullptr) {
	ClassInfo::registerObject("HookControl", this);
}

HookControl::~HookControl() {
	ClassInfo::unregisterObject("HookControl", this);
}

ClassInfo *HookControl::initClassInfo() {
	static const char *const parents[] = {"SpriteControl"};

	return new ClassInfo("HookControl", 1, 76, 500, reinterpret_cast<CreateInstanceFunction>(&HookControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&HookControl::serializeFieldsCallback), nullptr, 1, parents);
}

void *HookControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "HookControl", kInstanceKindHeap);
}

void HookControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

HookControl *HookControl::createInstance() {
	return new HookControl(0);
}

void HookControl::serializeFieldsCallback(HookControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void HookControl::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mHook", (void **)&_hook, ClassInfo::findByName("Control"));
}

void HookControl::dispatchEvent(const RefPtr<InterfaceEvent> &event) {
	BroadcastTarget::dispatchEvent(event);

	if (_hook)
		_hook->dispatchEvent(event);
}

int HookControl::onLeftDown(const Point *point) {
	if (_hook)
		return _hook->onLeftDown(point);

	return 0;
}

int HookControl::onMiddleDown(const Point *point) {
	if (_hook)
		return _hook->onMiddleDown(point);

	return 0;
}

int HookControl::onRightDown(const Point *point) {
	if (_hook)
		return _hook->onRightDown(point);

	return 0;
}

int HookControl::onMouseMove(const Point *point) {
	if (_hook)
		return _hook->onMouseMove(point);

	return 0;
}

int HookControl::onLeftUp(const Point *point) {
	if (_hook)
		return _hook->onLeftUp(point);

	return 0;
}

int HookControl::onMiddleUp(const Point *point) {
	if (_hook)
		return _hook->onMiddleUp(point);

	return 0;
}

int HookControl::onRightUp(const Point *point) {
	if (_hook)
		return _hook->onRightUp(point);

	return 0;
}

int HookControl::pollKeys() {
	if (_hook)
		return _hook->pollKeys();

	return 0;
}

int HookControl::onKeyDown(int key, int modifiers) {
	if (_hook)
		return _hook->onKeyDown(key, modifiers);

	return 0;
}

int HookControl::onKeyUp(int key, int modifiers) {
	if (_hook)
		return _hook->onKeyUp(key, modifiers);

	return 0;
}

int HookControl::onChar(int key, int modifiers) {
	if (_hook)
		return _hook->onChar(key, modifiers);

	return 0;
}

int HookControl::onLeftClick(const Point *point, int buttons) {
	if (_hook)
		return _hook->onLeftClick(point, buttons);

	return 0;
}

int HookControl::onRightClick(const Point *point, int buttons) {
	if (_hook)
		return _hook->onRightClick(point, buttons);

	return 0;
}

int HookControl::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	if (_hook)
		return _hook->onMouseMoveWithButtons(point, delta, buttons);

	return 0;
}

int HookControl::onDragBegin(const Point *point, const Point *delta, int buttons) {
	if (_hook)
		return _hook->onDragBegin(point, delta, buttons);

	return 0;
}

int HookControl::onDrag(const Point *point, const Point *delta, int buttons) {
	if (_hook)
		return _hook->onDrag(point, delta, buttons);

	return 0;
}

int HookControl::onDragEnd(const Point *point, int buttons) {
	if (_hook)
		return _hook->onDragEnd(point, buttons);

	return 0;
}

void HookControl::releaseResources() {
	if (_hook)
		_hook->releaseResources();
}

Control *HookControl::getControlAt(const Point *point) {
	Control *result = nullptr;

	if (containsPoint(point))
		result = this;

	if (result && _hook) {
		Control *found = _hook->getControlAt(point);
		if (found)
			return found;
	}

	return result;
}

bool HookControl::containsPoint(const Point *point) {
	if (_hook)
		return _hook->containsPoint(point);

	return Control::containsPoint(point);
}

void HookControl::invalidate() {
	if (_hook)
		_hook->invalidate();
	else
		Control::invalidate();
}

void HookControl::draw(int surface, const RectList *clip) {
	if (_visible) {
		SpriteControl::draw(surface, clip);

		if (_hook)
			_hook->draw(surface, clip);
	}
}

void HookControl::moveTo(const Point *position) {
	setPosition(position);

	if (_hook)
		_hook->moveBy(position->x - _rect.left, position->y - _rect.top);
}

CursorSpec *HookControl::getCursorAt(const Point *point) {
	CursorSpec *result = nullptr;

	if (containsPoint(point) && _hook)
		result = _hook->getCursorAt(point);

	if (result)
		return result;

	if (containsPoint(point))
		return _cursor;

	return nullptr;
}

ToolTipSpec *HookControl::getToolTipAt(const Point *point) {
	ToolTipSpec *result = nullptr;

	if (containsPoint(point) && _hook)
		result = _hook->getToolTipAt(point);

	if (result)
		return result;

	if (containsPoint(point))
		return _toolTip;

	return nullptr;
}

void HookControl::setHook(Control *hook, bool syncState) {
	if (_hook != hook) {
		if (!hook && (syncState || _visible)) {
			warning("HookControl::setHook(): null hook");
			return;
		}

		if (syncState) {
			if (_isActive)
				hook->enable();
			else
				hook->disable();
		}

		bool wasVisible = _visible;

		_hook = hook;

		if (wasVisible && hook->isVisible()) {
			InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

			hook->invalidate();
			interfaceMgr->_cursorDirty = true;
			interfaceMgr->_toolTipDirty = true;
			interfaceMgr->_lastToolTip = nullptr;
		}
	}
}

void HookControl::clearHook() {
	if (_hook && _visible && _hook->isVisible()) {
		InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

		_hook->invalidate();
		interfaceMgr->_lastToolTip = nullptr;
		interfaceMgr->_cursorDirty = true;
		interfaceMgr->_toolTipDirty = true;
	}

	_hook = nullptr;
}

HandsOffControl::HandsOffControl() : HookControl(g_engine->getScreenRect()) {
	ClassInfo::registerObject("HandsOffControl", this);

	setVisible(true);
	enable();
	setRect(g_engine->getScreenRect());

	_owner = InterfaceMgr::getTopOrPendingLayer();
	_owner->addChildFirst(this, true);

	setCursorByName("c_playaction");
}

HandsOffControl::HandsOffControl(int dynamicCtor) : HookControl(dynamicCtor), _owner(nullptr) {
	ClassInfo::registerObject("HandsOffControl", this);
}

HandsOffControl::~HandsOffControl() {
	ClassInfo::unregisterObject("HandsOffControl", this);

	if (_owner)
		_owner->removeChild(this);
	else
		warning("HandsOffControl::~HandsOffControl(): no owner layer");
}

ClassInfo *HandsOffControl::initClassInfo() {
	static const char *const parents[] = {"HookControl"};

	return new ClassInfo("HandsOffControl", 1, 84, 500, reinterpret_cast<CreateInstanceFunction>(&HandsOffControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&HandsOffControl::serializeFieldsCallback), nullptr, 1, parents);
}

void *HandsOffControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "HandsOffControl", kInstanceKindHeap);
}

void HandsOffControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

HandsOffControl *HandsOffControl::createInstance() {
	return new HandsOffControl(0);
}

void HandsOffControl::serializeFieldsCallback(HandsOffControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void HandsOffControl::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mOwner", (void **)&_owner, ClassInfo::findByName("Layer"));
}

int HandsOffControl::onLeftDown(const Point *point) {
	HookControl::onLeftDown(point);
	return 1;
}

int HandsOffControl::onMiddleDown(const Point *point) {
	HookControl::onMiddleDown(point);
	return 1;
}

int HandsOffControl::onRightDown(const Point *point) {
	HookControl::onRightDown(point);
	return 1;
}

int HandsOffControl::onMouseMove(const Point *point) {
	HookControl::onMouseMove(point);
	return 1;
}

int HandsOffControl::onLeftUp(const Point *point) {
	HookControl::onLeftUp(point);
	return 1;
}

int HandsOffControl::onMiddleUp(const Point *point) {
	HookControl::onMiddleUp(point);
	return 1;
}

int HandsOffControl::onRightUp(const Point *point) {
	HookControl::onRightUp(point);
	return 1;
}

int HandsOffControl::pollKeys() {
	HookControl::pollKeys();
	return 1;
}

int HandsOffControl::onKeyDown(int key, int modifiers) {
	if (_hook)
		_hook->onKeyDown(key, modifiers);

	return 1;
}

int HandsOffControl::onKeyUp(int key, int modifiers) {
	if (_hook)
		_hook->onKeyUp(key, modifiers);

	return 1;
}

int HandsOffControl::onChar(int key, int modifiers) {
	if (_hook)
		_hook->onChar(key, modifiers);

	return 1;
}

int HandsOffControl::onLeftClick(const Point *point, int buttons) {
	if (_hook)
		_hook->onLeftClick(point, buttons);

	return 1;
}

int HandsOffControl::onRightClick(const Point *point, int buttons) {
	if (_hook)
		_hook->onRightClick(point, buttons);

	return 1;
}

int HandsOffControl::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	if (_hook)
		_hook->onMouseMoveWithButtons(point, delta, buttons);

	return 1;
}

int HandsOffControl::onDragBegin(const Point *point, const Point *delta, int buttons) {
	if (_hook)
		_hook->onDragBegin(point, delta, buttons);

	return 1;
}

int HandsOffControl::onDrag(const Point *point, const Point *delta, int buttons) {
	if (_hook)
		_hook->onDrag(point, delta, buttons);

	return 1;
}

int HandsOffControl::onDragEnd(const Point *point, int buttons) {
	if (_hook)
		_hook->onDragEnd(point, buttons);

	return 1;
}

void HandsOffControl::invalidate() {
	if (_hook)
		HookControl::invalidate();
}

} // End of namespace Gk3

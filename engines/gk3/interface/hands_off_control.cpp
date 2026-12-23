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
#include "gk3/interface/hands_off_control.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

HandsOffControl::HandsOffControl() : HookControl(g_engine->getScreenRect()) {
	setVisible(true);
	enable();
	setRect(g_engine->getScreenRect());

	_owner = InterfaceMgr::getTopOrPendingLayer();
	_owner->addChildFirst(this, true);

	setCursorByName("c_playaction");
}

HandsOffControl::HandsOffControl(int dynamicCtor) : HookControl(dynamicCtor), _owner(nullptr) {
}

HandsOffControl::~HandsOffControl() {
	if (_owner)
		_owner->removeChild(this);
	else
		warning("HandsOffControl::~HandsOffControl(): no owner layer");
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

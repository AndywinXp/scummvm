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

#include "common/endian.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/g_notify_target.h"
#include "gk3/base/notify.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/mouse_trap.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

MouseTrap::MouseTrap(GNotifyTarget *target, const Point *position, const Point *size, Control *ignore, int trapKeys) {
	_rect = Rect(position, size);
	_ignore = ignore;
	_target = target;
	_trapKeys = trapKeys;
	setCursor(g_engine->getApp()->getCursorMgr()->getSpec(nullptr, 1));
}

MouseTrap::MouseTrap(int dynamicCtor) : Control(dynamicCtor), _ignore(nullptr), _target(nullptr), _trapKeys(0) {
}

MouseTrap::~MouseTrap() {
	Control::setVisible(false);
}

MouseTrap *MouseTrap::createInstance() {
	return new MouseTrap(0);
}

void MouseTrap::serializeFieldsCallback(MouseTrap *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void MouseTrap::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->persistInstanceReference("mIgnore", (void **)&_ignore, ClassInfo::findByName("Control"));
	persist->persistInstanceReference("mTarget", (void **)&_target, ClassInfo::findByName("GNotifyTarget"));
	Persist::persistValue(persist, "mTrapKeys", &_trapKeys, &defaultZero);
}

void MouseTrap::invalidate() {
}

int MouseTrap::onLeftDown(const Point *point) {
	return 1;
}

int MouseTrap::onMiddleDown(const Point *point) {
	return 1;
}

int MouseTrap::onRightDown(const Point *point) {
	return 1;
}

int MouseTrap::onMouseMove(const Point *point) {
	return 1;
}

int MouseTrap::onLeftUp(const Point *point) {
	if (!isInIgnoredControl(point))
		sendTrapNotify();

	return 1;
}

int MouseTrap::onMiddleUp(const Point *point) {
	if (!isInIgnoredControl(point))
		sendTrapNotify();

	return 1;
}

int MouseTrap::onRightUp(const Point *point) {
	if (!isInIgnoredControl(point))
		sendTrapNotify();

	return 1;
}

int MouseTrap::pollKeys() {
	return _trapKeys;
}

int MouseTrap::onKeyDown(int key, int modifiers) {
	if (_trapKeys)
		sendTrapNotify();

	return _trapKeys;
}

int MouseTrap::onKeyUp(int key, int modifiers) {
	return _trapKeys;
}

int MouseTrap::onChar(int key, int modifiers) {
	return _trapKeys;
}

int MouseTrap::onLeftClick(const Point *point, int buttons) {
	return 1;
}

int MouseTrap::onRightClick(const Point *point, int buttons) {
	return 1;
}

int MouseTrap::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	return 1;
}

int MouseTrap::onDragBegin(const Point *point, const Point *delta, int buttons) {
	return 1;
}

int MouseTrap::onDrag(const Point *point, const Point *delta, int buttons) {
	return 1;
}

int MouseTrap::onDragEnd(const Point *point, int buttons) {
	return 1;
}

void MouseTrap::sendTrapNotify() {
	if (!_target) {
		warning("MouseTrap::sendTrapNotify(): no notify target");
		return;
	}

	Notify notify(_target->getHandle(), MKTAG('M', 'O', 'U', 'T'));

	g_engine->postNotify(&notify);
}

bool MouseTrap::isInIgnoredControl(const Point *point) {
	return _ignore && _ignore->containsPoint(point);
}

} // End of namespace Gk3

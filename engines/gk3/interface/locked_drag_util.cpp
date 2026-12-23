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

#include "gk3/gk3.h"
#include "gk3/interface/control.h"
#include "gk3/interface/hide_cursor.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/locked_drag_util.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

LockedDragUtil::LockedDragUtil() : _control(nullptr), _useMouseSmoothing(true), _hideCursor(nullptr), _oldMouseSmoothing(false) {
}

LockedDragUtil::LockedDragUtil(int dynamicCtor) : _control(nullptr), _useMouseSmoothing(false), _hideCursor(nullptr), _oldMouseSmoothing(false) {
}

LockedDragUtil::~LockedDragUtil() {
	delete _hideCursor;
	_hideCursor = nullptr;
}

LockedDragUtil *LockedDragUtil::createInstance() {
	return new LockedDragUtil(0);
}

void LockedDragUtil::serializeFieldsCallback(LockedDragUtil *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LockedDragUtil::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	persist->persistInstanceReference("mControl", (void **)&_control, ClassInfo::findByName("Control"));
	Persist::persistBool(persist, "mUseMouseSmoothing", &_useMouseSmoothing, &defaultFalse);
	persist->persistInstanceReference("mHideCursor", (void **)&_hideCursor, ClassInfo::findByName("HideCursor"));
	Persist::persistBool(persist, "mOldMouseSmoothing", &_oldMouseSmoothing, &defaultFalse);
}

bool LockedDragUtil::hasCapture() {
	return _control && g_engine->getInterfaceMgr()->_mouseCaptured == _control;
}

void LockedDragUtil::onCaptureLost(int id) {
	if (id == 1026)
		stop(true);
}

void LockedDragUtil::recenterMouse(int unused) {
	if (hasCapture())
		g_engine->setMousePosition(g_engine->getScreenCenter());
}

void LockedDragUtil::start() {
	if (!hasCapture()) {
		_oldMouseSmoothing = g_engine->getMouseSmoothingEnabled();
		g_engine->setMouseSmoothingEnabled(_useMouseSmoothing);
	}

	g_engine->getInterfaceMgr()->setMouseCapture(_control);
	delete _hideCursor;
	_hideCursor = new HideCursor(true);
}

void LockedDragUtil::stop(bool force) {
	if (hasCapture() || force)
		g_engine->setMouseSmoothingEnabled(_oldMouseSmoothing);

	g_engine->getInterfaceMgr()->releaseMouseCaptureIf(_control);
	delete _hideCursor;
	_hideCursor = nullptr;
}

} // End of namespace Gk3

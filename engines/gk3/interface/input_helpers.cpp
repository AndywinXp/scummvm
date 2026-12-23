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
#include "gk3/host/g_mouse.h"
#include "gk3/interface/app.h"
#include "gk3/interface/control.h"
#include "gk3/interface/cursor.h"
#include "gk3/interface/hide_cursor.h"
#include "gk3/interface/hold_button.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/locked_drag_util.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

HideCursor::HideCursor(bool saveOldPos) : _saveOldPos(saveOldPos) {
	if (!g_engine->getHideCursorCount()) {
		Cursor *cursor = g_engine->getApp()->getInterfaceMgr()->_cursor;

		g_engine->setHideCursorOldFading(cursor->isFadingEnabled());
		cursor->setFadingEnabled(false);
		GMouse::instance().showCursor(false);
	}

	g_engine->setHideCursorCount(g_engine->getHideCursorCount() + 1);
	g_engine->getMousePosition(&_pos);
}

HideCursor::HideCursor(int dynamicCtor) : _saveOldPos(false), _pos(0, 0) {
}

HideCursor::~HideCursor() {
	if (_saveOldPos) {
		g_engine->setMousePosition(&_pos);
	} else {
		g_engine->getMousePosition(&_pos);
		g_engine->onMouseMove(&_pos);
	}

	g_engine->setHideCursorCount(g_engine->getHideCursorCount() - 1);

	if (g_engine->getHideCursorCount() <= 0) {
		g_engine->setHideCursorCount(0);
		GMouse::instance().showCursor(true);

		if (Gk3Engine::hasInterfaceMgr())
			g_engine->getApp()->getInterfaceMgr()->_cursor->setFadingEnabled(g_engine->getHideCursorOldFading());
	}
}

HideCursor *HideCursor::createInstance() {
	return new HideCursor(0);
}

void HideCursor::serializeFieldsCallback(HideCursor *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void HideCursor::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistBool(persist, "mSaveOldPos", &_saveOldPos, &defaultFalse);
	Persist::persistPointWithDefault(persist, "mPos", &_pos.x);
}

void HideCursor::serializeStatics(Persist *persist) {
	const int32 defaultZero = 0;
	const bool defaultFalse = false;
	int count = g_engine->getHideCursorCount();
	bool oldFading = g_engine->getHideCursorOldFading();

	Persist::persistValue(persist, "msHideCursorCount", &count, &defaultZero);
	Persist::persistBool(persist, "msOldFading", &oldFading, &defaultFalse);
	g_engine->setHideCursorCount(count);
	g_engine->setHideCursorOldFading(oldFading);
}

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

HoldButton::HoldButton() : Button(), _lastUpdate(0), _initDelay(500), _delay(0), _running(false) {
}

HoldButton::HoldButton(int dynamicCtor) : Button(dynamicCtor), _lastUpdate(0), _initDelay(0), _delay(0), _running(false) {
}

HoldButton::~HoldButton() {
}

HoldButton *HoldButton::createInstance() {
	return new HoldButton(0);
}

void HoldButton::serializeFieldsCallback(HoldButton *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void HoldButton::serializeFields(Persist *persist, int version) {
	const uint32 defaultZero = 0;
	const bool defaultFalse = false;

	Persist::persistValue(persist, "mLastUpdate", &_lastUpdate, &defaultZero);
	Persist::persistValue(persist, "mInitDelay", &_initDelay, &defaultZero);
	Persist::persistValue(persist, "mDelay", &_delay, &defaultZero);
	Persist::persistBool(persist, "mRunning", &_running, &defaultFalse);
}

int HoldButton::onLeftDown(const Point *point) {
	int result = Button::onLeftDown(point);
	if (result) {
		_running = false;
		_lastUpdate = g_engine->getLayerTime();
		return 1;
	}

	return result;
}

int HoldButton::onLeftUp(const Point *point) {
	int result = Button::onLeftUp(point);
	if (result) {
		_lastUpdate = 0;
		_running = false;
		return 1;
	}

	return result;
}

void HoldButton::update(uint32 now) {
	if (_mode == 2 || _mode == 3) {
		uint32 delay = _running ? _delay : _initDelay;
		if (delay <= now - _lastUpdate) {
			_running = true;
			_lastUpdate = now;
			g_engine->postNotify(&_notify);
		}
	}
}

} // End of namespace Gk3

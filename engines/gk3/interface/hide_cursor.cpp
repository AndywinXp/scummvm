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
#include "gk3/interface/cursor.h"
#include "gk3/interface/hide_cursor.h"
#include "gk3/interface/interface_mgr.h"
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

} // End of namespace Gk3

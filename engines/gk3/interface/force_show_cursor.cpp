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

#include "gk3/host/g_mouse.h"
#include "gk3/interface/force_show_cursor.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ForceShowCursor::ForceShowCursor() {
	_oldShowCount = GMouse::instance().getShowCount();
	GMouse::instance().setCursorVisible(true);
}

ForceShowCursor::ForceShowCursor(int dynamicCtor) : _oldShowCount(0) {
}

ForceShowCursor::~ForceShowCursor() {
	GMouse::instance().setShowCount(_oldShowCount);
}

ForceShowCursor *ForceShowCursor::createInstance() {
	return new ForceShowCursor(0);
}

void ForceShowCursor::serializeFieldsCallback(ForceShowCursor *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ForceShowCursor::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mOldShowCount", &_oldShowCount, &defaultZero);
}

} // End of namespace Gk3

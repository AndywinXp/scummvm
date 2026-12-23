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
#include "gk3/dev/report_scope.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"

namespace Gk3 {

void InterfaceMgr::dumpLayerInfo(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	int32 count = (int32)_layerStack.size();
	for (int32 position = count; position > 0; position--) {
		const LayerStackEntry &entry = _layerStack[position - 1];
		const char *ambient = "'do not save'";

		if (entry.sndPauseCookie.get())
			ambient = "'save'";

		const Rect &rect = entry.layer->getRect();

		scope.print("Layer %02d (%s): ambient=%s, rect={%d,%d,%d,%d}\n", count - position, entry.layer->getLayerName().c_str(), ambient, rect.left, rect.top, rect.right, rect.bottom);
	}
}

void InterfaceMgr::dumpInputState(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	scope.print("mouse capture is %s\n", _mouseCaptured ? "on" : "off");
	scope.print("keyboard capture is %s\n", _keyCaptured ? "on" : "off");
	scope.print("current modifiers:\n");

	uint32 state = g_engine->getButtonAndModifierState(0);
	if (state) {
		if ((state & 1) == 1)
			scope.print("left mouse button\n");

		if ((state & 2) == 2)
			scope.print("middle mouse button\n");

		if ((state & 4) == 4)
			scope.print("right mouse button\n");

		if ((state & 8) == 8)
			scope.print("shift key\n");

		if ((state & 0x10) == 0x10)
			scope.print("control key\n");

		if ((state & 0x20) == 0x20)
			scope.print("alt key\n");
	} else {
		scope.print("none\n");
	}
}

} // End of namespace Gk3

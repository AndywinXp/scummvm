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

#include "video/quicktime/vr/nodes.h"

namespace QuickTimeVr {

void ViewHistory::push(uint32 nodeId, const ViewState &view) {
	if (nodeId == 0)
		return;

	ViewSnapshot snapshot;
	snapshot.nodeId = nodeId;
	snapshot.view = view;
	_stack.push_back(snapshot);
}

bool ViewHistory::pop(ViewSnapshot &snapshot) {
	if (_stack.empty())
		return false;

	snapshot = _stack.back();
	_stack.pop_back();
	return true;
}

} // End of namespace QuickTimeVr

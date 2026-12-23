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
#include "gk3/interface/fake_control.h"

namespace Gk3 {

FakeControl::FakeControl() : Control() {
	Rect rect(0, 0, 1, 1);

	Control::setRect(&rect);
	BroadcastTarget::enable();

	if (GMouse::instance().getShowCount() > 0) {
		Control::setVisible(true);
		GMouse::instance().showCursor(true);
	}
}

FakeControl::FakeControl(int dynamicCtor) : Control(dynamicCtor) {
}

FakeControl::~FakeControl() {
}

FakeControl *FakeControl::createInstance() {
	return new FakeControl(0);
}

void FakeControl::setVisible(bool visible) {
	Control::setVisible(visible);
	GMouse::instance().showCursor(visible);
}

void FakeControl::invalidate() {
}

} // End of namespace Gk3

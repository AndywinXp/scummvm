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

#include "gk3/events/action_event.h"
#include "gk3/interface/control.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"

namespace Gk3 {

void InterfaceMgr::setMouseCapture(Control *control) {
	Control *previous = _mouseCaptured;

	_mouseCaptured = control;

	if (previous)
		previous->dispatchEvent(ActionEvent::create(1026));
}

void InterfaceMgr::releaseMouseCapture() {
	Control *previous = _mouseCaptured;

	_mouseCaptured = nullptr;

	if (previous)
		previous->dispatchEvent(ActionEvent::create(1026));
}

void InterfaceMgr::releaseMouseCaptureIf(Control *control) {
	if (_mouseCaptured == control)
		releaseMouseCapture();
}

void InterfaceMgr::setKeyCapture(Control *control) {
	EventHandler *previous = _keyCaptured;

	_keyCaptured = control;

	if (previous)
		previous->dispatchEvent(ActionEvent::create(1027));
}

void InterfaceMgr::releaseKeyCapture() {
	EventHandler *previous = _keyCaptured;

	_keyCaptured = nullptr;

	if (previous)
		previous->dispatchEvent(ActionEvent::create(1027));
}

void InterfaceMgr::releaseKeyCaptureIf(Control *control) {
	if (_keyCaptured == control)
		releaseKeyCapture();
}

bool InterfaceMgr::isLayerOnStack(Layer *layer) {
	for (int32 i = (int32)_layerStack.size() - 1; i >= 0; i--) {
		if (_layerStack[i].layer == layer)
			return true;
	}

	return false;
}

void InterfaceMgr::removeLayerFromStack(Layer *layer) {
	for (uint32 i = 0; i < _layerStack.size(); i++) {
		if (_layerStack[i].layer == layer) {
			_layerStack.remove_at(i);
			return;
		}
	}
}

void InterfaceMgr::invalidateCursorAndToolTip(Control *control) {
	_cursorDirty = true;

	if ((void *)control != (void *)_toolTip) {
		_lastToolTip = nullptr;
		_toolTipDirty = true;
	}
}

} // End of namespace Gk3

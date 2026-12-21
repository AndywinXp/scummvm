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
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"

namespace Gk3 {

int32 InterfaceMgr::getTopLayerTime(int32 currentTime) {
	if (_layerStack.empty()) {
		warning("InterfaceMgr::getTopLayerTime(): the layer stack is empty");
		return currentTime;
	}

	Layer *layer = _layerStack.back().layer;

	if (!layer->_isActive)
		currentTime = layer->_savedTime;

	return currentTime - layer->_timeDelay;
}

Layer *InterfaceMgr::getTopOrPendingLayer() {
	InterfaceMgr *interfaceMgr = Gk3Engine::getInterfaceMgr();
	if (!interfaceMgr) {
		warning("InterfaceMgr::getTopOrPendingLayer(): no interface manager");
		return nullptr;
	}

	if (interfaceMgr->_pendingLayer)
		return interfaceMgr->_pendingLayer;

	if (interfaceMgr->_layerStack.empty()) {
		warning("InterfaceMgr::getTopOrPendingLayer(): the layer stack is empty");
		return nullptr;
	}

	return interfaceMgr->_layerStack.back().layer;
}

} // End of namespace Gk3

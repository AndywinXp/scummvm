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
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"

namespace Gk3 {

bool Gk3Engine::hasApp() {
	return g_engine && g_engine->_app;
}

InterfaceMgr *Gk3Engine::getInterfaceMgr() {
	if (!hasApp()) {
		warning("Gk3Engine::getInterfaceMgr(): there is no application object");
		return nullptr;
	}

	return g_engine->_app->getInterfaceMgr();
}

bool Gk3Engine::hasInterfaceMgr() {
	return hasApp() && g_engine->_app->getInterfaceMgr();
}

int32 Gk3Engine::getLayerTime() {
	int32 currentTime = getTime();
	InterfaceMgr *interfaceMgr = getInterfaceMgr();

	if (!interfaceMgr) {
		warning("Gk3Engine::getLayerTime(): there is no interface manager");
		return currentTime;
	}

	return interfaceMgr->getTopLayerTime(currentTime);
}

} // End of namespace Gk3

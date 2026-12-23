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
#include "gk3/interface/app.h"

namespace Gk3 {

void App::addCallback(int event, AppCallbackFunction function, bool oneShot) {
	AppCallback callback;

	callback.event = event;
	callback.function = function;
	callback.oneShot = oneShot;
	g_engine->getAppCallbacks().push_back(callback);
}

void App::fireCallbacks(int event) {
	Common::Array<AppCallback> &callbacks = g_engine->getAppCallbacks();
	uint32 count = callbacks.size();
	for (uint32 i = 0; i < count && i < callbacks.size(); i++) {
		if (callbacks[i].event != event)
			continue;

		AppCallbackFunction function = callbacks[i].function;

		if (callbacks[i].oneShot)
			callbacks[i].event = 0;

		function();
	}
}

void App::destroyCallbackList() {
	g_engine->getAppCallbacks().clear();
}

} // End of namespace Gk3

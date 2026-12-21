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

#include "common/array.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/callback.h"
#include "gk3/base/callback_mgr.h"
#include "gk3/base/notify.h"

namespace Gk3 {

CallbackMgr::CallbackMgr() : GNotifyTarget() {
	_nextCode = 1;
}

CallbackMgr::CallbackMgr(int dynamicCtor) : GNotifyTarget(dynamicCtor) {
	_nextCode = 1;
}

CallbackMgr::~CallbackMgr() {
	Common::Array<Common::Pair<int, int> > &queue = g_engine->getNotifyQueue();

	for (uint32 i = 0; i < queue.size(); i++) {
		if (queue[i].first == getHandle()) {
			int code = queue[i].second;

			if (_callbacks.contains(code)) {
				delete _callbacks[code];
				_callbacks.erase(code);
			}

			queue[i].first = 0;
			queue[i].second = 0;
		}
	}

	for (Common::HashMap<int, Callback *>::iterator it = _callbacks.begin(); it != _callbacks.end(); ++it)
		delete it->_value;
}

int CallbackMgr::addCallback(Callback *callback) {
	int code = _nextCode++;

	_callbacks[code] = callback;
	return code;
}

void CallbackMgr::onNotifyTarget(int code) {
	if (!_callbacks.contains(code)) {
		warning("CallbackMgr::onNotifyTarget(): unknown callback code %d", code);
		return;
	}

	Callback *callback = _callbacks[code];

	if (callback->isReady()) {
		_callbacks.erase(code);
		callback->execute();
		delete callback;
	} else {
		Notify notify(getHandle(), code);

		g_engine->postNotify(&notify);
	}
}

} // End of namespace Gk3

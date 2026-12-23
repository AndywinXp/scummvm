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

#include "common/events.h"
#include "common/system.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

void Gk3Engine::runFrame() {
	int32 time = getTime();

	renderFullFrame(time);

	for (int32 i = 0; i < _modelTable->getCount(); i++) {
		GModel *model = (GModel *)*_modelTable->elementAt(i);
		if (model)
			model->resetFrameFlags();
	}

	if (!_lastLocalUpdateTime || _lastLocalUpdateTime > (uint32)time)
		_lastLocalUpdateTime = time;

	uint32 elapsed = time - _lastLocalUpdateTime;

	_lastLocalUpdateTime = time;
	updateResources(elapsed);

	if (_soundMgr)
		_soundMgr->update();

	dispatchNotifications();
}

bool Gk3Engine::pumpMessages() {
	collectEvents();

	while (!_messageQueue.empty()) {
		EngineMessage message = _messageQueue.front();

		_messageQueue.pop_front();
		dispatchMessage(message);

		if (shouldQuit()) {
			_messageQueue.clear();
			return true;
		}

		if (_suspended <= 0)
			dispatchNotifications();

		collectEvents();
	}

	if (shouldQuit())
		return true;

	if (_suspended <= 0) {
		runFrame();
		advanceFrameCounter();
	} else {
		g_system->delayMillis(10);
	}

	return false;
}

} // End of namespace Gk3

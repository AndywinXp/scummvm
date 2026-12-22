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
#include "gk3/sound/g_sound_mgr.h"
#include "gk3/sound/sound_thread.h"

namespace Gk3 {

SoundThread::SoundThread() : _lastFastTick(0), _lastSlowTick(0), _slowInterval(1), _fastUpdateEnabled(true) {
}

void SoundThread::start() {
	uint32 now = g_engine->getSystemTime();

	_lastFastTick = now;
	_lastSlowTick = now;
}

void SoundThread::tick(GSoundMgr *soundMgr) {
	uint32 now = g_engine->getSystemTime();
	uint32 fastElapsed = now - _lastFastTick;
	if (fastElapsed >= 50) {
		_lastFastTick = now;
		soundMgr->updateVoices();

		if (_fastUpdateEnabled)
			soundMgr->updateFades(fastElapsed);
	}

	uint32 slowElapsed = now - _lastSlowTick;
	if (slowElapsed >= _slowInterval) {
		_lastSlowTick = now;
		soundMgr->updateStreams();
	}
}

} // End of namespace Gk3

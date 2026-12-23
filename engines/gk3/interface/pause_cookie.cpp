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
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/pause_cookie.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

PauseCookie::PauseCookie() : GPauseCookie(false) {
}

PauseCookie::PauseCookie(int dynamicCtor) : GPauseCookie(dynamicCtor) {
}

PauseCookie::~PauseCookie() {
}

PauseCookie *PauseCookie::createInstance() {
	return new PauseCookie(0);
}

bool PauseCookie::shouldPause(int soundHandle) {
	GSoundMgr *soundMgr = g_engine->getSoundMgr();
	if (!soundMgr) {
		warning("PauseCookie::shouldPause(): there is no sound manager");
		return false;
	}

	int channel = soundMgr->getSoundChannel(soundHandle);
	if (channel == 1) {
		LayerMgr *layerMgr = g_engine->getApp() ? g_engine->getApp()->getLayerMgr() : nullptr;
		if (!layerMgr) {
			warning("PauseCookie::shouldPause(): there is no layer manager");
			return false;
		}

		if (layerMgr->getTopLayerIndex() != 15)
			return false;
	} else if (channel == 4 || channel == 2) {
		return false;
	}

	return !soundMgr->isSoundActive(soundHandle);
}

} // End of namespace Gk3

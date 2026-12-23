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
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

static const uint32 kChannelGlobal = 16;

void Gk3Engine::setChannelEnabled(uint32 channelMask, bool enabled) {
	for (uint32 channel = 1; channel != 0; channel <<= 1) {
		if ((channelMask & channel) == 0)
			continue;

		if (channel == kChannelGlobal)
			_soundMgr->setEnabled(enabled);
		else
			_soundMgr->setChannelEnabled(channel, enabled);
	}
}

bool Gk3Engine::isChannelEnabled(int channel) {
	if (channel == kChannelGlobal)
		return _soundMgr->isEnabled();

	return _soundMgr->isChannelEnabled(channel);
}

void Gk3Engine::setChannelVolume(uint32 channelMask, int volume) {
	for (uint32 channel = 1; channel != 0; channel <<= 1) {
		if ((channelMask & channel) == 0)
			continue;

		if (channel == kChannelGlobal)
			_soundMgr->setMasterVolume((float)volume);
		else
			_soundMgr->setChannelVolume(channel, (float)volume);
	}
}

void Gk3Engine::setListener(const Vec3 *position, float yaw, float pitch) {
	if (_soundMgr)
		_soundMgr->setListener(position, yaw, pitch);
}

int Gk3Engine::getChannelVolume(int channel) {
	double volume;

	if (channel == kChannelGlobal) {
		volume = _soundMgr->getMasterVolume();
	} else {
		const ChannelSettings *settings = _soundMgr->findChannel(channel);
		if (!settings) {
			warning("Gk3Engine::getChannelVolume(): channel %d does not exist", channel);
			return 0;
		}

		volume = settings->volume;
	}

	return (int)(volume + 0.5);
}

} // End of namespace Gk3

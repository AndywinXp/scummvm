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
#include "gk3/sound/volume_scope.h"

namespace Gk3 {

VolumeScope::VolumeScope() {
}

VolumeScope::~VolumeScope() {
	for (uint i = 0; i < _entries.size(); i++)
		restoreVolumeEntry(&_entries[i]);
}

void VolumeScope::restoreVolumeEntry(const VolumeEntry *entry) {
	g_engine->setChannelEnabled(entry->channelType, entry->previousEnabled);
}

void VolumeScope::set(int channelType, bool enabled, bool stopSounds) {
	bool previousEnabled = g_engine->isChannelEnabled(channelType);
	if (previousEnabled != enabled) {
		VolumeEntry entry;

		entry.channelType = channelType;
		entry.previousEnabled = previousEnabled;
		_entries.push_back(entry);
		g_engine->setChannelEnabled(channelType, enabled);
	}

	if (stopSounds) {
		if (channelType == 16)
			g_engine->getSoundMgr()->stopAllSounds(true);
		else
			g_engine->getSoundMgr()->stopChannel(channelType);
	}
}

} // End of namespace Gk3

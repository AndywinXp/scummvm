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

#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

GSoundMgr::GSoundMgr() {
}

GSoundMgr::~GSoundMgr() {
}

int GSoundMgr::playSound2D(int channelType, const char *name, float volume, bool loop, int priority, const Notify *notify) {
	warning("GSoundMgr::playSound2D(): the sound manager is not available, '%s' is not played", name);
	return 0;
}

int GSoundMgr::playSound3D(int channelType, const char *name, float volume, bool loop, int priority, const Vec3 *position, float minDistance, float maxDistance, const Notify *notify) {
	warning("GSoundMgr::playSound3D(): the sound manager is not available, '%s' is not played", name);
	return 0;
}

void GSoundMgr::preloadSound(int channelType, const char *name, int positional, bool loop) {
	warning("GSoundMgr::preloadSound(): the sound manager is not available, '%s' is not loaded", name);
}

void GSoundMgr::pauseSound(int handle) {
	warning("GSoundMgr::pauseSound(): the sound manager is not available");
}

void GSoundMgr::resumeSound(int handle) {
	warning("GSoundMgr::resumeSound(): the sound manager is not available");
}

void GSoundMgr::stopSound(int handle, bool immediate) {
	warning("GSoundMgr::stopSound(): the sound manager is not available");
}

void GSoundMgr::fadeSound(int handle, float volume, int duration, int stopAtEnd, const Notify *notify) {
	warning("GSoundMgr::fadeSound(): the sound manager is not available");
}

void GSoundMgr::setSoundFinishedNotify(int handle, const Notify *notify) {
	warning("GSoundMgr::setSoundFinishedNotify(): the sound manager is not available");
}

} // End of namespace Gk3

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

#ifndef GK3_SOUND_G_SOUND_MGR_H
#define GK3_SOUND_G_SOUND_MGR_H

#include "common/scummsys.h"

#include "gk3/base/vec3.h"

namespace Gk3 {

class Notify;

class GSoundMgr {
public:
	GSoundMgr();
	~GSoundMgr();

	int playSound2D(int channelType, const char *name, float volume, bool loop, int priority, const Notify *notify);
	int playSound3D(int channelType, const char *name, float volume, bool loop, int priority, const Vec3 *position, float minDistance, float maxDistance, const Notify *notify);
	void preloadSound(int channelType, const char *name, int positional, bool loop);
	void pauseSound(int handle);
	void resumeSound(int handle);
	void stopSound(int handle, bool immediate);
	void fadeSound(int handle, float volume, int duration, int stopAtEnd, const Notify *notify);
	void setSoundFinishedNotify(int handle, const Notify *notify);
};

} // End of namespace Gk3

#endif // GK3_SOUND_G_SOUND_MGR_H

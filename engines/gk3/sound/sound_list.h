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

#ifndef GK3_SOUND_SOUND_LIST_H
#define GK3_SOUND_SOUND_LIST_H

#include "common/array.h"
#include "common/list.h"
#include "common/scummsys.h"
#include "common/util.h"

#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

class GSound;

struct SoundPriority {
	bool operator<(const SoundPriority &other) const;

	float key;
	GSound *sound;
};

class SoundList {
public:
	SoundList();
	~SoundList();

	void add(GSound *sound);
	void clear();
	void removeAll(bool postNotify);
	void removeChannel(int channelType);
	void updateSoftware3D();
	void updateFades(uint32 elapsedMs);
	void updateStreams();
	void pauseAll(int kind);
	void resumeAll(int kind);
	void refreshVolumes();
	void dump();
	GSound *find(int soundId);
	int findByName(const char *name);
	int32 countHardware3D();
	void remove(GSound *sound, bool postNotify);
	void flushPending(bool silent);
	void fadeOutMatching(GSoundMgr::SoundPredicate predicate, int userData, int fadeMs);
	void pauseMatching(GSoundMgr::SoundPredicate predicate, int userData);
	void removeMatching(GSoundMgr::SoundPredicate predicate, int userData, bool postNotify);
	void updateVoices();

private:
	Common::List<GSound *> _sounds;
	Common::Array<Common::Pair<GSound *, bool> > _pending;
};

} // End of namespace Gk3

#endif // GK3_SOUND_SOUND_LIST_H

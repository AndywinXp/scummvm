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

#ifndef GK3_GAME_SND_TRACK_PRS_H
#define GK3_GAME_SND_TRACK_PRS_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/game/snd_track_node.h"

namespace Gk3 {

class GConfigFile;
class SndTrackSound;

class SndTrackPrs : public SndTrackNode {
public:
	SndTrackPrs();
	~SndTrackPrs() override;

	void save(GConfigFile *file) override;

	SndTrackSound *pickRandomSound();
	int32 getSoundCount() const;
	int32 indexOfSound(const SndTrackSound *sound) const;
	SndTrackSound *getSound(int index) const;
	void addSound(SndTrackSound *sound) { _sounds.push_back(sound); }

private:
	Common::Array<SndTrackSound *> _sounds;
};

} // End of namespace Gk3

#endif // GK3_GAME_SND_TRACK_PRS_H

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
#include "gk3/game/snd_track_prs.h"
#include "gk3/game/snd_track_sound.h"

namespace Gk3 {

SndTrackPrs::SndTrackPrs() : SndTrackNode(kNodePrs) {
}

SndTrackPrs::~SndTrackPrs() {
	for (uint32 i = 0; i < _sounds.size(); i++)
		delete _sounds[i];
}

void SndTrackPrs::save(GConfigFile *file) {
	if (_sounds.size() == 1) {
		_sounds[0]->saveAs("SOUND", file);
	} else {
		for (uint32 i = 0; i < _sounds.size(); i++)
			_sounds[i]->saveAs("PRS", file);
	}
}

SndTrackSound *SndTrackPrs::pickRandomSound() {
	if (getSoundCount() > 0) {
		int32 count = getSoundCount();
		SndTrackSound *sound = _sounds[g_engine->getRandomValue() % count];
		if (sound->passesRandomCheck())
			return sound;
	}

	return nullptr;
}

int32 SndTrackPrs::getSoundCount() const {
	return (int32)_sounds.size();
}

int32 SndTrackPrs::indexOfSound(const SndTrackSound *sound) const {
	int32 index = 0;
	while ((uint32)index < _sounds.size() && _sounds[index] != sound)
		index++;

	return index;
}

SndTrackSound *SndTrackPrs::getSound(int index) const {
	if (index < 0 || (uint32)index >= _sounds.size())
		return nullptr;

	// Index 1 returns the first sound and index n > 1 returns sound n - 1, as the original does
	if (index > 1)
		return _sounds[index - 1];

	return _sounds[0];
}

} // End of namespace Gk3

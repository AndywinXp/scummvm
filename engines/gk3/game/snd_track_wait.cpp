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

#include "gk3/config/g_config_file.h"
#include "gk3/game/snd_track_wait.h"

namespace Gk3 {

SndTrackWait::SndTrackWait() : SndTrackNode(kNodeWait), _minWaitMs(0), _maxWaitMs(0), _repeat(0), _random(100) {
}

SndTrackWait::~SndTrackWait() {
}

void SndTrackWait::save(GConfigFile *file) {
	SndTrackWait defaults;

	file->addSection("WAIT");

	if (defaults._minWaitMs != _minWaitMs)
		file->setInt("MinWaitMS", _minWaitMs);

	if (defaults._maxWaitMs != _maxWaitMs)
		file->setInt("MaxWaitMS", _maxWaitMs);

	if (defaults._repeat != _repeat)
		file->setInt("Repeat", _repeat);

	if (defaults._random != _random)
		file->setInt("Random", _random);
}

} // End of namespace Gk3

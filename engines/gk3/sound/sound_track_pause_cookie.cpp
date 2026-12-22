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

#include "gk3/config/g_config_file.h"
#include "gk3/sound/sound_track_pause_cookie.h"

namespace Gk3 {

SoundTrackPauseCookie::SoundTrackPauseCookie() {
}

SoundTrackPauseCookie::SoundTrackPauseCookie(int dynamicCtor) {
}

SoundTrackPauseCookie::~SoundTrackPauseCookie() {
	for (uint32 i = 0; i < _pausedSndTracks.size(); i++)
		delete _pausedSndTracks[i];
}

void SoundTrackPauseCookie::addTrack(GConfigFile *track) {
	if (!track) {
		warning("SoundTrackPauseCookie::addTrack(): the track is null");
		return;
	}

	_pausedSndTracksNames.push_back(Common::String(track->getFileName()));
	_pausedSndTracks.push_back(track);
}

} // End of namespace Gk3

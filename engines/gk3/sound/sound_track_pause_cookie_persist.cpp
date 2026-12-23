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
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/sound/sound_track_pause_cookie.h"

namespace Gk3 {

SoundTrackPauseCookie *SoundTrackPauseCookie::createInstance() {
	return new SoundTrackPauseCookie(0);
}

void SoundTrackPauseCookie::serializeFieldsCallback(SoundTrackPauseCookie *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SoundTrackPauseCookie::serializeFields(Persist *persist, int version) {
	persist->serializeStringVector("pausedSndTracksNames", &_pausedSndTracksNames, kScopePrefix);
	persistTracks(persist, "pausedSndTracks");

	if (persist->isSaving())
		return;

	for (uint32 i = 0; i < _pausedSndTracks.size(); i++) {
		if (i >= _pausedSndTracksNames.size()) {
			warning("SoundTrackPauseCookie::serializeFields(): track %u has no saved name", i);
			break;
		}

		GConfigFile *track = _pausedSndTracks[i];
		if (!track) {
			warning("SoundTrackPauseCookie::serializeFields(): track %u was not restored", i);
			continue;
		}

		if (Common::strlcpy(track->_fileName, _pausedSndTracksNames[i].c_str(), sizeof(track->_fileName)) >= sizeof(track->_fileName))
			warning("SoundTrackPauseCookie::serializeFields(): the name of track %u is too long", i);
	}
}

bool SoundTrackPauseCookie::persistTracks(Persist *persist, const char *name) {
	PersistScope scope(persist, name, kScopeObject);
	int32 count = (int32)_pausedSndTracks.size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);
	if (count < 0) {
		warning("SoundTrackPauseCookie::persistTracks(): negative count %d", count);
		count = 0;
	}

	_pausedSndTracks.resize(count, nullptr);

	if (!persist->persistVectorElements(_pausedSndTracks.begin(), _pausedSndTracks.end()))
		result = false;

	return result;
}

} // End of namespace Gk3

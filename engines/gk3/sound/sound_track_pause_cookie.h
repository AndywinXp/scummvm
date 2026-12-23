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

#ifndef GK3_SOUND_SOUND_TRACK_PAUSE_COOKIE_H
#define GK3_SOUND_SOUND_TRACK_PAUSE_COOKIE_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

namespace Gk3 {

class ClassInfo;
class GConfigFile;
class Persist;

class SoundTrackPauseCookie {
public:
	SoundTrackPauseCookie();
	explicit SoundTrackPauseCookie(int dynamicCtor);
	virtual ~SoundTrackPauseCookie();

	static void *operator new(size_t size);

	void addTrack(GConfigFile *track);
	const Common::Array<GConfigFile *> &getTracks() const { return _pausedSndTracks; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SoundTrackPauseCookie *object, Persist *persist, int version);
	static SoundTrackPauseCookie *createInstance();
	static ClassInfo *initClassInfo();

private:
	SoundTrackPauseCookie(const SoundTrackPauseCookie &other);
	SoundTrackPauseCookie &operator=(const SoundTrackPauseCookie &other);

	bool persistTracks(Persist *persist, const char *name);

	Common::Array<Common::String> _pausedSndTracksNames;
	Common::Array<GConfigFile *> _pausedSndTracks;
};

} // End of namespace Gk3

#endif // GK3_SOUND_SOUND_TRACK_PAUSE_COOKIE_H

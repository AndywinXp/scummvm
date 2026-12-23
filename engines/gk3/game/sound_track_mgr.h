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

#ifndef GK3_GAME_SOUND_TRACK_MGR_H
#define GK3_GAME_SOUND_TRACK_MGR_H

#include "common/list.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/broadcast_target.h"

namespace Gk3 {

class ClassInfo;
class Notify;
class Persist;
class SndTrack;
class SoundTrackPauseCookie;

class SoundTrackMgr : public BroadcastTarget {
public:
	SoundTrackMgr();
	explicit SoundTrackMgr(int dynamicCtor);
	~SoundTrackMgr() override;

	void onEvent(int id) override;

	void init();
	void stopTracksOfType(int typeMask, const Notify *notify);
	void stopAllTracks();
	void destroyAllTracks();
	void startAllTracks();
	void playTrack(const char *name, bool startNow);
	void stopTrack(const char *name, const Notify *notify);
	void fadeOutTrack(const char *name);
	void resumeTrack(const char *name);
	void destroyTrack(SndTrack *track);
	void pauseTracks(SoundTrackPauseCookie *cookie, int typeMask, bool stopNow);
	void resumeTracks(SoundTrackPauseCookie *cookie);
	SndTrack *findActiveTrack(const char *name);
	SndTrack *findPreloadedTrack(const char *name);
	void addTrack(SndTrack *track, bool startNow);
	SndTrack *getOrLoadTrack(const char *name);
	void preloadTrack(const char *name);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SoundTrackMgr *object, Persist *persist, int version);
	static SoundTrackMgr *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

private:
	static SndTrack *loadTrack(const char *name);
	static SndTrack *findTrackInList(const char *name, const Common::List<SndTrack *> &tracks);
	static bool listLacksTrack(const Common::List<SndTrack *> &tracks, const SndTrack *track);
	static Common::String appendStkExtension(const char *name);

	Common::List<SndTrack *> _activeTracks;
	Common::List<SndTrack *> _preloadedTracks;
	SoundTrackPauseCookie *_persistCookie;
};

} // End of namespace Gk3

#endif // GK3_GAME_SOUND_TRACK_MGR_H

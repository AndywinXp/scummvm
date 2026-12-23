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

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/config/g_config_file.h"
#include "gk3/game/snd_track.h"
#include "gk3/game/sound_track_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sound/sound_track_pause_cookie.h"

namespace Gk3 {

SoundTrackMgr::SoundTrackMgr() : BroadcastTarget(), _persistCookie(nullptr) {
}

SoundTrackMgr::SoundTrackMgr(int dynamicCtor) : BroadcastTarget(dynamicCtor), _persistCookie(nullptr) {
}

SoundTrackMgr::~SoundTrackMgr() {
	destroyAllTracks();

	for (Common::List<SndTrack *>::iterator it = _preloadedTracks.begin(); it != _preloadedTracks.end(); ++it)
		delete *it;
}

SoundTrackMgr *SoundTrackMgr::createInstance() {
	return new SoundTrackMgr(0);
}

void SoundTrackMgr::serializeFieldsCallback(SoundTrackMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SoundTrackMgr::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("persistCookie", (void **)&_persistCookie, ClassInfo::findByName("SoundTrackPauseCookie"));
}

void SoundTrackMgr::onEvent(int id) {
	if (id == 1125) {
		_persistCookie = new SoundTrackPauseCookie();
		pauseTracks(_persistCookie, 31, false);
	} else if (id == 1126 || id == 1128) {
		if (_persistCookie) {
			resumeTracks(_persistCookie);

			delete _persistCookie;
			_persistCookie = nullptr;
		}
	}
}

void SoundTrackMgr::init() {
}

void SoundTrackMgr::stopTracksOfType(int typeMask, const Notify *notify) {
	const Notify *pending = notify;

	for (Common::List<SndTrack *>::iterator it = _activeTracks.begin(); it != _activeTracks.end(); ++it) {
		SndTrack *track = *it;
		if (!track->isStopping() && (track->getSoundType() & typeMask)) {
			track->stop(pending);
			pending = nullptr;
		}
	}

	if (pending) {
		Notify remaining(pending);

		remaining.postAndClear();
	}
}

void SoundTrackMgr::stopAllTracks() {
	for (Common::List<SndTrack *>::iterator it = _activeTracks.begin(); it != _activeTracks.end(); ++it)
		(*it)->stop(nullptr);
}

void SoundTrackMgr::destroyAllTracks() {
	stopAllTracks();

	for (Common::List<SndTrack *>::iterator it = _activeTracks.begin(); it != _activeTracks.end(); ++it)
		delete *it;

	_activeTracks.clear();

	if (_persistCookie) {
		delete _persistCookie;
		_persistCookie = nullptr;
	}
}

void SoundTrackMgr::startAllTracks() {
	for (Common::List<SndTrack *>::iterator it = _activeTracks.begin(); it != _activeTracks.end(); ++it)
		(*it)->start();
}

void SoundTrackMgr::playTrack(const char *name, bool startNow) {
	SndTrack *track = findActiveTrack(name);
	if (!track)
		track = getOrLoadTrack(name);

	addTrack(track, startNow);
}

void SoundTrackMgr::stopTrack(const char *name, const Notify *notify) {
	SndTrack *track = findActiveTrack(name);
	if (track) {
		track->stop(notify);
	} else {
		Notify remaining(notify);

		remaining.postAndClear();
	}
}

void SoundTrackMgr::fadeOutTrack(const char *name) {
	SndTrack *track = findActiveTrack(name);
	if (track)
		track->stopSound(false);
}

void SoundTrackMgr::resumeTrack(const char *name) {
	SndTrack *track = findActiveTrack(name);
	if (track)
		track->resume();
}

void SoundTrackMgr::destroyTrack(SndTrack *track) {
	_activeTracks.remove(track);
	delete track;
}

void SoundTrackMgr::pauseTracks(SoundTrackPauseCookie *cookie, int typeMask, bool stopNow) {
	Common::List<SndTrack *> pausedTracks;

	for (Common::List<SndTrack *>::iterator it = _activeTracks.begin(); it != _activeTracks.end(); ++it) {
		SndTrack *track = *it;
		if (!track->isStopping() && (track->getSoundType() & typeMask)) {
			GConfigFile *config = new GConfigFile(track->getTrackName().c_str());

			track->save(config);
			cookie->addTrack(config);
			track->stopSound(stopNow);
			pausedTracks.push_back(track);
		}
	}

	for (Common::List<SndTrack *>::iterator it = pausedTracks.begin(); it != pausedTracks.end(); ++it)
		destroyTrack(*it);
}

void SoundTrackMgr::resumeTracks(SoundTrackPauseCookie *cookie) {
	const Common::Array<GConfigFile *> &tracks = cookie->getTracks();
	for (uint32 i = 0; i < tracks.size(); i++) {
		GConfigFile *config = tracks[i];
		if (!config) {
			warning("SoundTrackMgr::resumeTracks(): the saved state of track %u is missing", i);
			continue;
		}

		SndTrack *track = new SndTrack(config->getFileName());

		track->load(config);
		addTrack(track, true);
	}
}

SndTrack *SoundTrackMgr::findActiveTrack(const char *name) {
	return findTrackInList(name, _activeTracks);
}

SndTrack *SoundTrackMgr::findPreloadedTrack(const char *name) {
	return findTrackInList(name, _preloadedTracks);
}

SndTrack *SoundTrackMgr::findTrackInList(const char *name, const Common::List<SndTrack *> &tracks) {
	Common::String fileName = appendStkExtension(name);

	for (Common::List<SndTrack *>::const_iterator it = tracks.begin(); it != tracks.end(); ++it) {
		if (Gk3Engine::stringsEqualIgnoreCase((*it)->getTrackName().c_str(), fileName.c_str()))
			return *it;
	}

	return nullptr;
}

Common::String SoundTrackMgr::appendStkExtension(const char *name) {
	Common::String fileName(name);
	if (fileName.find('.') == Common::String::npos)
		fileName += ".stk";

	return fileName;
}

bool SoundTrackMgr::listLacksTrack(const Common::List<SndTrack *> &tracks, const SndTrack *track) {
	Common::List<SndTrack *>::const_iterator it = tracks.begin();
	while (it != tracks.end() && *it != track)
		++it;

	return it == tracks.end();
}

void SoundTrackMgr::addTrack(SndTrack *track, bool startNow) {
	if (!track)
		return;

	if (listLacksTrack(_activeTracks, track))
		_activeTracks.push_back(track);

	if (startNow)
		track->start();
}

SndTrack *SoundTrackMgr::getOrLoadTrack(const char *name) {
	Common::String fileName = appendStkExtension(name);
	SndTrack *track = findPreloadedTrack(fileName.c_str());
	if (track)
		_preloadedTracks.remove(track);
	else
		track = loadTrack(fileName.c_str());

	return track;
}

SndTrack *SoundTrackMgr::loadTrack(const char *name) {
	SndTrack *track = nullptr;
	GConfigFile config(name);
	if (config.load(nullptr)) {
		track = new SndTrack(name);
		track->load(&config);
	}

	return track;
}

void SoundTrackMgr::preloadTrack(const char *name) {
	Common::String fileName = appendStkExtension(name);
	if (!findPreloadedTrack(fileName.c_str())) {
		SndTrack *track = loadTrack(fileName.c_str());
		if (track)
			_preloadedTracks.push_back(track);
	}
}

} // End of namespace Gk3

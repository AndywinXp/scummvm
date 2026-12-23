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
#include "gk3/base/notify.h"
#include "gk3/game/generics.h"
#include "gk3/game/sound_track_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

int Generics::enableSound(const char *soundType, int enable) {
	uint32 mask = Gk3Engine::getSoundTypeByName(soundType);
	if (mask) {
		g_engine->setChannelEnabled(mask, enable != 0);
		return 0;
	}

	return 1;
}

int Generics::getVolume(int *out, const char *soundType) {
	uint32 mask = Gk3Engine::getSoundTypeByName(soundType);
	if (mask) {
		*out = g_engine->getChannelVolume(mask);
		return 0;
	}

	return 1;
}

int Generics::playSound(int preload, const Notify *wait, const char *soundName) {
	if (preload)
		g_engine->getSoundMgr()->preloadSound(1, soundName, 0, false);
	else
		g_engine->getSoundMgr()->playSound2D(1, soundName, 100.0f, false, 10, wait);

	return 0;
}

int Generics::playSoundTrack(const char *soundTrackName) {
	return playSoundTrack(0, soundTrackName);
}

int Generics::playSoundTrack(int preload, const char *soundTrackName) {
	if (preload)
		g_engine->getApp()->getSoundTrackMgr()->preloadTrack(soundTrackName);
	else
		g_engine->getApp()->getSoundTrackMgr()->playTrack(soundTrackName, true);

	return 0;
}

int Generics::setVolume(const char *soundType, int volume) {
	uint32 mask = Gk3Engine::getSoundTypeByName(soundType);
	if (mask) {
		g_engine->setChannelVolume(mask, volume);
		return 0;
	}

	return 1;
}

int Generics::stopSound(const char *soundName) {
	GSoundMgr *soundMgr = g_engine->getSoundMgr();
	int sound = soundMgr->findSoundByName(soundName);
	if (sound)
		soundMgr->stopSound(sound, true);

	return 0;
}

int Generics::stopSoundTrack(const Notify *wait, const char *soundTrackName) {
	Notify notify(wait);

	g_engine->getApp()->getSoundTrackMgr()->stopTrack(soundTrackName, &notify);
	return 0;
}

int Generics::stopAllSounds() {
	g_engine->getSoundMgr()->stopAllSounds(true);
	return 0;
}

int Generics::stopAllSoundTracks() {
	g_engine->getApp()->getSoundTrackMgr()->destroyAllTracks();
	return 0;
}

} // End of namespace Gk3

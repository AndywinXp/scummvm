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
#include "gk3/anim/g_anim_events_x_stop_sound_track.h"
#include "gk3/base/notify.h"
#include "gk3/game/sound_track_mgr.h"
#include "gk3/interface/app.h"

namespace Gk3 {

GAnimEventsXStopSoundTrack::GAnimEventsXStopSoundTrack(int32 frame, const char *trackName) : GAnimEventsXDerived(frame, 0, kAnimEventXSoundTrack), _trackName(trackName) {
}

GAnimEventsXStopSoundTrack::GAnimEventsXStopSoundTrack(const GAnimEventsXStopSoundTrack *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask) {
}

GAnimEventsX *GAnimEventsXStopSoundTrack::clone(GAnim *anim) {
	return new GAnimEventsXStopSoundTrack(this);
}

GAnimEventsXStopSoundTrack *GAnimEventsXStopSoundTrack::parseStopSoundTrack(int32 frame, char *text) {
	if (text && *text)
		return new GAnimEventsXStopSoundTrack(frame, text);

	return nullptr;
}

void GAnimEventsXStopSoundTrack::execute(GAnim *anim) {
	Notify notify(0, 0);

	g_engine->getApp()->getSoundTrackMgr()->stopTrack(_trackName.c_str(), &notify);
}

} // End of namespace Gk3

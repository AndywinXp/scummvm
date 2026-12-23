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

#ifndef GK3_ANIM_G_ANIM_EVENTS_X_STOP_SOUND_TRACK_H
#define GK3_ANIM_G_ANIM_EVENTS_X_STOP_SOUND_TRACK_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/anim/g_anim_events_x_derived.h"

namespace Gk3 {

class GAnimEventsXStopSoundTrack : public GAnimEventsXDerived {
public:
	GAnimEventsXStopSoundTrack(int32 frame, const char *trackName);
	explicit GAnimEventsXStopSoundTrack(const GAnimEventsXStopSoundTrack *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;

	static GAnimEventsXStopSoundTrack *parseStopSoundTrack(int32 frame, char *text);

private:
	Common::String _trackName;
};

} // End of namespace Gk3

#endif // GK3_ANIM_G_ANIM_EVENTS_X_STOP_SOUND_TRACK_H

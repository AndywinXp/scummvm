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

#ifndef GK3_ANIM_G_ANIM_MOUTH_EVENTS_H
#define GK3_ANIM_G_ANIM_MOUTH_EVENTS_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/anim/g_anim_events_x_derived.h"

namespace Gk3 {

class GAnimEventsXLipSynch;

struct GAnimMouthEvent {
	GAnimMouthEvent() : timeMs(0x7FFFFFFF), mouthIndex(0) {}

	uint32 timeMs;
	int32 mouthIndex;
};

class GAnimMouthEvents : public GAnimEventsXDerived {
public:
	explicit GAnimMouthEvents(int actorId);
	explicit GAnimMouthEvents(const GAnimMouthEvents *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void stop() override;
	void update(int32 frame) override;
	void preload() override;
	void acquire() override;
	void release() override;

	void setEndTimeFromFrames(int32 frames);
	void addMouthEvent(const GAnimEventsXLipSynch *lipSynch);
	uint32 mouthIndexFromName(const Common::String &name);
	const Common::String *selectMouth(uint32 playedMs, uint32 amplitude);

	static bool collectItem(GAnimEventsX *event, void *list);

private:
	void resolveSoundHandle();
	void sortMouthEvents();

	Common::Array<GAnimMouthEvent> _events;
	uint32 _currentEvent;
	uint32 _lastTimeMs;
	int32 _currentMouth;
	int _actorId;
	GAnim *_ownerAnim;
	int _soundHandle;
	bool _soundLookupFailed;
	Common::Array<Common::String> _mouthNames;
	uint32 _endTimeMs;
};

} // End of namespace Gk3

#endif // GK3_ANIM_G_ANIM_MOUTH_EVENTS_H

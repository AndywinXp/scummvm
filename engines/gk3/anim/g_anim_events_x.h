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

#ifndef GK3_ANIM_G_ANIM_EVENTS_X_H
#define GK3_ANIM_G_ANIM_EVENTS_X_H

#include "common/scummsys.h"

namespace Gk3 {

class GAnim;

enum AnimEventCategory {
	kAnimEventAction = 1,
	kAnimEventModelTexture = 2,
	kAnimEventModelVisibility = 4,
	kAnimEventSceneTexture = 8,
	kAnimEventSceneVisibility = 16,
	kAnimEventSound = 32,
	kAnimEventNotify = 64,
	kAnimEventMorph = 128,
	kAnimEventExtended = 256
};

enum AnimEventFlags {
	kAnimEventFlagPause = 1,
	kAnimEventFlagResume = 2,
	kAnimEventFlagAnimStopped = 4,
	kAnimEventFlagUpdate = 8,
	kAnimEventFlagStop = 16
};

class GAnimEventsX {
public:
	GAnimEventsX(int32 frame, int32 category, uint32 flags);
	virtual ~GAnimEventsX();

	virtual GAnimEventsX *clone(GAnim *anim) = 0;
	virtual void execute(GAnim *anim) = 0;
	virtual void preload();
	virtual void acquire();
	virtual void release();
	virtual void pause();
	virtual void resume();
	virtual void stop();
	virtual void onAnimStopped(int keepNotify);
	virtual void update(int32 frame);

	int32 getFrame() const { return _frame; }
	int32 getCategory() const { return _category; }
	uint32 getFlags() const { return _flags; }
	uint32 getSequence() const { return _sequence; }

protected:
	int32 _frame;
	int32 _category;
	uint32 _flags;
	uint32 _sequence;

private:
	static uint32 _nextSequence;
};

} // End of namespace Gk3

#endif // GK3_ANIM_G_ANIM_EVENTS_X_H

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

#ifndef GK3_ANIM_G_ANIM_EVENTS_X_GLANCE_H
#define GK3_ANIM_G_ANIM_EVENTS_X_GLANCE_H

#include "common/scummsys.h"

#include "gk3/anim/g_anim_events_x_derived.h"
#include "gk3/base/point.h"

namespace Gk3 {

class GAnimEventsXGlance : public GAnimEventsXDerived {
public:
	GAnimEventsXGlance(int32 frame, int actorId, int32 lookX, int32 lookY, int32 durationFrames);
	GAnimEventsXGlance(int32 frame, int actorId, int32 leftX, int32 leftY, int32 rightX, int32 rightY, int32 durationFrames);
	explicit GAnimEventsXGlance(const GAnimEventsXGlance *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;

	static GAnimEventsX *parse(int32 frame, char *text);

private:
	int _actorId;
	Point _leftEyeLook;
	Point _rightEyeLook;
	int32 _durationFrames;
};

} // End of namespace Gk3

#endif // GK3_ANIM_G_ANIM_EVENTS_X_GLANCE_H

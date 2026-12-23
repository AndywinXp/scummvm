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

#ifndef GK3_ANIM_G_ANIM_EVENTS_X_DERIVED_H
#define GK3_ANIM_G_ANIM_EVENTS_X_DERIVED_H

#include "common/scummsys.h"

#include "gk3/anim/g_anim_events_x.h"

namespace Gk3 {

enum AnimEventXType {
	kAnimEventXMood = 0x1,
	kAnimEventXBlink = 0x4,
	kAnimEventXGlance = 0x8,
	kAnimEventXSpeaker = 0x10,
	kAnimEventXCaption = 0x20,
	kAnimEventXDialogue = 0x40,
	kAnimEventXDialogueCue = 0x80,
	kAnimEventXCamera = 0x100,
	kAnimEventXLipSynch = 0x200,
	kAnimEventXFootstep = 0x400,
	kAnimEventXActorCue = 0x1000,
	kAnimEventXFaceTexture = 0x2000,
	kAnimEventXSheep = 0x4000,
	kAnimEventXSoundTrack = 0x8000,
	kAnimEventXSpeakerCaption = 0x10000
};

class GAnimEventsXDerived : public GAnimEventsX {
public:
	GAnimEventsXDerived(int32 frame, uint32 flags, uint32 typeMask) : GAnimEventsX(frame, kAnimEventExtended, flags), _typeMask(typeMask) {}

	uint32 getTypeMask() const { return _typeMask; }

protected:
	uint32 _typeMask;
};

} // End of namespace Gk3

#endif // GK3_ANIM_G_ANIM_EVENTS_X_DERIVED_H

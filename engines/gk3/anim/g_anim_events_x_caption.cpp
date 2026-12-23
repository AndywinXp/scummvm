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
#include "gk3/anim/g_anim.h"
#include "gk3/anim/g_anim_events_x_caption.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/interface/app.h"

namespace Gk3 {

GAnimEventsXCaption::GAnimEventsXCaption(int32 frame, const char *captionText) : GAnimEventsXDerived(frame, 0, kAnimEventXCaption), _captionText(captionText) {
}

GAnimEventsXCaption::GAnimEventsXCaption(const GAnimEventsXCaption *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _captionText(source->_captionText) {
}

GAnimEventsX *GAnimEventsXCaption::clone(GAnim *anim) {
	return new GAnimEventsXCaption(this);
}

GAnimEventsX *GAnimEventsXCaption::parse(int32 frame, char *text) {
	return new GAnimEventsXCaption(frame, text);
}

void GAnimEventsXCaption::execute(GAnim *anim) {
	g_engine->getApp()->getDialogueMgr()->setCaption(anim->getName(), _captionText.c_str());
}

} // End of namespace Gk3

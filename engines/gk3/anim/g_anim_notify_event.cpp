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

#include "common/str.h"

#include "gk3/gk3.h"
#include "gk3/anim/g_anim.h"
#include "gk3/anim/g_anim_notify_event.h"

namespace Gk3 {

GAnimNotifyEvent::GAnimNotifyEvent(int32 frame, int target, int code, const char *text) : GAnimEventsX(frame, kAnimEventNotify, 0), _notify(target, code), _text(nullptr) {
	if (text) {
		uint32 size = strlen(text) + 1;

		_text = new char[size];
		Common::strlcpy(_text, text, size);
	}
}

GAnimNotifyEvent::~GAnimNotifyEvent() {
	delete[] _text;
}

GAnimEventsX *GAnimNotifyEvent::clone(GAnim *anim) {
	return new GAnimNotifyEvent(_frame, _notify.getTarget(), _notify.getCode(), _text);
}

void GAnimNotifyEvent::execute(GAnim *anim) {
	if (_text) {
		int32 curFrame = anim->getCurFrame();
		int animHandle = g_engine->loadAnimHandle(anim->getName(), -1, 0);

		g_engine->onIllegalAnimNotify(animHandle, curFrame, _text);
	} else {
		g_engine->postNotify(&_notify);
	}
}

} // End of namespace Gk3

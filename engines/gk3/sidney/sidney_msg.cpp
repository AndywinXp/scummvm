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

#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_msg.h"

namespace Gk3 {

SidneyMsg::SidneyMsg() : lines(0), fidget(false), allowEasySkip(false) {
	notify.setTarget(0);
	notify.setCode(0);
}

SidneyMsg::SidneyMsg(const SidneyMsg &other) {
	me = other.me;
	notify.setTarget(other.notify.getTarget());
	notify.setCode(other.notify.getCode());
	lines = other.lines;
	fidget = other.fidget;
	allowEasySkip = other.allowEasySkip;
}

SidneyMsg &SidneyMsg::operator=(const SidneyMsg &other) {
	me = other.me;
	notify.setTarget(other.notify.getTarget());
	notify.setCode(other.notify.getCode());
	lines = other.lines;
	fidget = other.fidget;
	allowEasySkip = other.allowEasySkip;
	return *this;
}

bool SidneyMsg::persist(Persist *persist, const char *name) {
	const int32 defaultZeroInt = 0;
	const bool defaultBoolFalse = false;

	persist->beginObject(name);

	bool result = Persist::persistString(persist, "me", &me);

	if (!notify.persistWithoutAutoSend(persist, "notify"))
		result = false;

	if (!Persist::persistValue(persist, "lines", &lines, &defaultZeroInt))
		result = false;

	if (!Persist::persistBool(persist, "fidget", &fidget, &defaultBoolFalse))
		result = false;

	if (!Persist::persistBool(persist, "allowEasySkip", &allowEasySkip, &defaultBoolFalse))
		result = false;

	persist->endObject();
	return result;
}

} // End of namespace Gk3

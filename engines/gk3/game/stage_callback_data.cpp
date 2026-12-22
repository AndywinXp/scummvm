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

#include "gk3/game/stage_callback_data.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

StageCallbackData::StageCallbackData() {
	location = 0;
	timeblock = 0;
	force = false;
}

bool StageCallbackData::persist(Persist *persist, const char *name) {
	const int defaultLocation = 0;
	const int defaultTimeblock = 0;
	const bool defaultFalse = false;

	persist->beginObject(name);

	bool result = persist->persistLocationName("mLocation", &location, &defaultLocation);

	if (!persist->persistTimeBlockText("mTime", &timeblock, &defaultTimeblock))
		result = false;

	if (!Persist::persistBool(persist, "mForce", &force, &defaultFalse))
		result = false;

	persist->endObject();

	if (!notify.persistWithoutAutoSend(persist, "mNotify"))
		return false;

	return result;
}

} // End of namespace Gk3

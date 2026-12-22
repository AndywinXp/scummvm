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

#include "gk3/game/dialogue_cam_spec.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

DialogueCamSpec::DialogueCamSpec() {
	isFinal = false;
	isInitial = false;
}

bool DialogueCamSpec::persist(Persist *persist, const char *name) {
	const bool defaultFalse = false;

	persist->beginObject(name);
	spec.persistFields(persist);

	bool result = Persist::persistString(persist, "dialogue", &dialogue);

	if (!Persist::persistBool(persist, "final", &isFinal, &defaultFalse))
		result = false;

	if (!Persist::persistBool(persist, "initial", &isInitial, &defaultFalse))
		result = false;

	persist->endObject();
	return result;
}

bool DialogueCamSpec::operator==(const DialogueCamSpec &other) const {
	return spec == other.spec;
}

} // End of namespace Gk3

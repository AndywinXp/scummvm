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

#include "gk3/game/listener_spec.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ListenerSpec::ListenerSpec() {
	actor = 0;
}

bool ListenerSpec::persist(Persist *persist, const char *name) {
	const int defaultNoun = 0;

	persist->beginObject(name);

	bool result = Persist::persistString(persist, "dialogue", &dialogue);

	if (!persist->persistNounText("actor", &actor, &defaultNoun))
		result = false;

	if (!Persist::persistString(persist, "talk", &talk))
		result = false;

	if (!Persist::persistString(persist, "listen", &listen))
		result = false;

	if (!Persist::persistString(persist, "enter", &enter))
		result = false;

	if (!Persist::persistString(persist, "exit", &exitAnim))
		result = false;

	persist->endObject();
	return result;
}

bool ListenerSpec::operator==(const ListenerSpec &other) const {
	return dialogue.compareToIgnoreCase(other.dialogue) == 0 && actor == other.actor;
}

} // End of namespace Gk3

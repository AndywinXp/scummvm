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

#include "common/textconsole.h"

#include "gk3/gk3.h"

namespace Gk3 {

static const int kActorGenderCount = 34;

static const int kActorGenders[kActorGenderCount] = {
	0, 1, 1, 1, 1, 2, 2, 1, 1, 1,
	2, 1, 1, 2, 1, 2, 1, 2, 1, 2,
	1, 1, 2, 1, 1, 1, 1, 2, 1, 2,
	1, 1, 1, 1
};

int Gk3Engine::getActorGender(int actor, int *gender) {
	int index = actorToTableIndex(actor);
	if (index < 0 || index >= kActorGenderCount) {
		warning("Gk3Engine::getActorGender(): actor index %d is outside the table", actor);
		*gender = 0;
		return 0;
	}

	*gender = kActorGenders[index];
	return *gender;
}

} // End of namespace Gk3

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

#include "gk3/game/avoid_list.h"

namespace Gk3 {

bool AvoidList::isSameAs(const AvoidList *other) const {
	if (size() != other->size())
		return false;

	for (uint32 i = 0; i < size(); i++) {
		const AvoidEntry *found = other->findActor((*this)[i].actor);
		if (!found || (*this)[i].differsFrom(found))
			return false;
	}

	return true;
}

AvoidEntry *AvoidList::findActor(const Actor *actor) {
	for (uint32 i = 0; i < size(); i++) {
		if ((*this)[i].actor == actor)
			return &(*this)[i];
	}

	return nullptr;
}

const AvoidEntry *AvoidList::findActor(const Actor *actor) const {
	for (uint32 i = 0; i < size(); i++) {
		if ((*this)[i].actor == actor)
			return &(*this)[i];
	}

	return nullptr;
}

} // End of namespace Gk3

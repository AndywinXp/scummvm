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

#include "gk3/game/path_link.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

PathLink::PathLink() : _forward(0) {
}

PathLink::PathLink(int dynamicCtor) : _forward(0) {
}

PathLink::~PathLink() {
}

PathLink *PathLink::createInstance() {
	return new PathLink(0);
}

void PathLink::serializeFieldsCallback(PathLink *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void PathLink::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	Persist::persistString(persist, "destinationSegment", &_destinationSegment);
	Persist::persistValue(persist, "fForward", &_forward, &defaultZeroInt);
	Persist::persistString(persist, "destinationNode", &_destinationNode);
}

} // End of namespace Gk3

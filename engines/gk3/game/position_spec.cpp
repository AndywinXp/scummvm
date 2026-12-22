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

#include "gk3/game/position_spec.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

PositionSpec::PositionSpec() {
	position = Vec3::huge;
	heading = 0.0f;
}

bool PositionSpec::persist(Persist *persist, const char *name) {
	const float defaultZeroFloat = 0.0f;

	persist->beginObject(name);

	bool result = Persist::persistString(persist, "label", &label);

	if (!Persist::persistVec3(persist, "pos", &position, &Vec3::zero))
		result = false;

	if (!Persist::persistValue(persist, "heading", &heading, &defaultZeroFloat))
		result = false;

	if (!Persist::persistString(persist, "camera", &camera))
		result = false;

	persist->endObject();
	return result;
}

bool PositionSpec::operator==(const PositionSpec &other) const {
	return label.compareToIgnoreCase(other.label) == 0;
}

} // End of namespace Gk3

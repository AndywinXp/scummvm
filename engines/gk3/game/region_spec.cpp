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

#include "gk3/game/region_spec.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

RegionSpec::RegionSpec() {
	rect = Vec4::invalid;
}

bool RegionSpec::persist(Persist *persist, const char *name) {
	persist->beginObject(name);

	bool result = Persist::persistString(persist, "label", &label);

	if (!Persist::persistVec4(persist, "rect", &rect, &Vec4::zero))
		result = false;

	persist->endObject();
	return result;
}

bool RegionSpec::operator==(const RegionSpec &other) const {
	return label.compareToIgnoreCase(other.label) == 0;
}

} // End of namespace Gk3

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

#include "gk3/interface/hot_spot_spec.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

HotSpotSpec::HotSpotSpec() : SpecBase(), disabled(false), rect(0, 0, 0, 0) {
}

bool HotSpotSpec::operator==(const HotSpotSpec &other) const {
	return nameEquals(&other);
}

Common::String HotSpotSpec::toString() const {
	return SpecBase::toString("HotSpotSpec");
}

bool HotSpotSpec::persist(Persist *persist, const char *label) {
	persist->beginObject(label);

	bool result = SpecBase::persistFields(persist);

	if (!persistFields(persist))
		result = false;

	persist->endObject();
	return result;
}

bool HotSpotSpec::persistFields(Persist *persist) {
	const bool defaultFalse = false;

	bool result = Persist::persistBool(persist, "disabled", &disabled, &defaultFalse);

	if (!Persist::persistRectWithDefault(persist, "rect", &rect.left))
		return false;

	return result;
}

} // End of namespace Gk3

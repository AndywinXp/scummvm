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

#include "gk3/gk3.h"
#include "gk3/graphics/plane.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

bool Persist::persistPlane(Persist *persist, const char *name, Plane *plane) {
	const float defaultZeroFloat = 0.0f;
	bool result = true;

	persist->beginObject(name);

	if (!persistVec3(persist, "N", &plane->normal, &Vec3::zero))
		result = false;

	if (!persistValue(persist, "D", &plane->distance, &defaultZeroFloat))
		result = false;

	persist->endObject();
	return result;
}

bool Persist::persistPlaneArray(const char *name, Plane *begin, Plane *end, int32 fixedCount) {
	PersistScope scope(this, name, fixedCount);
	bool result = true;
	int32 index = 0;

	for (Plane *current = begin; current != end; current++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);
		if (!persistPlane(this, key.c_str(), current))
			result = false;

		index++;
	}

	return result;
}

} // End of namespace Gk3

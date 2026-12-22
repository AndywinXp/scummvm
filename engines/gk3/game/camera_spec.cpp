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

#include "gk3/game/camera_spec.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

CameraSpec::CameraSpec() {
	angle = Vec2::invalid;
	position = Vec3::huge;
	fov = 0.0f;
}

bool CameraSpec::persist(Persist *persist, const char *name) {
	persist->beginObject(name);

	bool result = persistFields(persist);

	persist->endObject();
	return result;
}

bool CameraSpec::persistFields(Persist *persist) {
	const float defaultZeroFloat = 0.0f;

	bool result = Persist::persistString(persist, "label", &label);

	if (!Persist::persistVec2(persist, "angle", &angle, &Vec2::zero))
		result = false;

	if (!Persist::persistVec3(persist, "pos", &position, &Vec3::zero))
		result = false;

	if (!Persist::persistValue(persist, "FOV", &fov, &defaultZeroFloat))
		return false;

	return result;
}

bool CameraSpec::operator==(const CameraSpec &other) const {
	return label.compareToIgnoreCase(other.label) == 0;
}

} // End of namespace Gk3

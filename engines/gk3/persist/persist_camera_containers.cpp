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

#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/gk3.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

bool Persist::persistMapStringCameraAngle(const char *name, Common::StableMap<Common::String, CameraAngle *, StringLessNoCase> *map, int32 kind) {
	bool result = true;
	PersistScope scope(this, name, kind);
	int32 count = 0;
	const int32 defaultIndex = 0;
	const Common::String emptyValue;
	Common::String countKey = scope.getName() + "-count";

	if (_isSaving) {
		count = map->size();
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		int32 index = 0;

		for (Common::StableMap<Common::String, CameraAngle *, StringLessNoCase>::iterator it = map->begin(); it != map->end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key = it->first;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistString(this, keyName.c_str(), &key))
				result = false;

			if (!persistInstanceReference(valueName.c_str(), (void **)&it->second, ClassInfo::findByName("CameraAngle")))
				result = false;

			index++;
		}
	} else {
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		map->clear();

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key;
			CameraAngle *angle = nullptr;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistString(this, keyName.c_str(), &key, &emptyValue))
				result = false;

			if (!persistInstanceReference(valueName.c_str(), (void **)&angle, ClassInfo::findByName("CameraAngle")))
				result = false;

			(*map)[key] = angle;
		}
	}

	return result;
}

} // End of namespace Gk3

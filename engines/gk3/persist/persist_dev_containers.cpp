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
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

bool Persist::persistIntStringMap(const char *name, Common::StableMap<int32, Common::String> *map, int32 kind) {
	bool result = true;
	PersistScope scope(this, name, kind);
	const int32 defaultZero = 0;
	int32 count = (int32)map->size();
	Common::String countKey = scope.getName() + "-count";

	if (_isSaving) {
		if (!persistInt(this, countKey.c_str(), &count, &defaultZero))
			result = false;

		int32 index = 0;

		for (Common::StableMap<int32, Common::String>::iterator it = map->begin(); it != map->end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			int32 key = it->first;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistValue(this, keyName.c_str(), &key, &defaultZero))
				result = false;

			if (!persistStringFlagged(this, valueName.c_str(), &it->second))
				result = false;

			index++;
		}
	} else {
		if (!persistInt(this, countKey.c_str(), &count, &defaultZero))
			result = false;

		map->clear();

		Common::String value;

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			int32 key;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistValue(this, keyName.c_str(), &key))
				result = false;

			if (!persistStringFlagged(this, valueName.c_str(), &value))
				result = false;

			(*map)[key] = value;
		}
	}

	return result;
}

} // End of namespace Gk3

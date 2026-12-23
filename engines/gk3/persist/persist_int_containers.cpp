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
#include "gk3/base/rect.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

bool Persist::persistIntVector(const char *name, Common::Array<int32> *vector, int32 kind) {
	PersistScope scope(this, name, kind);
	int32 count = (int32)vector->size();
	Common::String countKey = scope.getName() + "-count";
	bool result = persistInt(this, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistIntVector(): negative count %d", count);
		count = 0;
	}

	vector->resize(count);

	if (count && !persistIntArrayElements(&(*vector)[0], &(*vector)[0] + count, &scope))
		result = false;

	return result;
}

bool Persist::persistIntRectMap(const char *name, Common::StableMap<int32, Rect> *map, int32 kind) {
	PersistScope scope(this, name, kind);
	const int defaultModelRef = 0;
	const int32 defaultRect[4] = { 0, 0, 0, 0 };
	const int32 defaultIndex = 0;
	bool result = true;
	Common::String countKey = scope.getName() + "-count";
	int32 count = (int32)map->size();

	if (_isSaving) {
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		int32 index = 0;

		for (Common::StableMap<int32, Rect>::iterator it = map->begin(); it != map->end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";
			int key = it->first;
			if (!persistModelHandle(keyName.c_str(), &key, &defaultModelRef))
				result = false;

			if (!serializeRect(this, valueName.c_str(), &it->second.left, defaultRect))
				result = false;

			index++;
		}
	} else {
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		map->clear();

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";
			int key = 0;
			Rect rect;

			if (!persistModelHandle(keyName.c_str(), &key, &defaultModelRef))
				result = false;

			if (!serializeRect(this, valueName.c_str(), &rect.left, defaultRect))
				result = false;

			(*map)[key] = rect;
		}
	}

	return result;
}

} // End of namespace Gk3

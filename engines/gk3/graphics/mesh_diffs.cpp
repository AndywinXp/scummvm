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
#include "gk3/graphics/mesh_diffs.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

bool MeshDiffs::persist(Persist *persist, const char *name) {
	const uint32 defaultZeroUnsigned = 0;

	persist->beginObject(name);

	bool result = Persist::persistHexValue(persist, "mMeshDiffs", &flags, &defaultZeroUnsigned);

	PersistScope scope(persist, "mMeshGroups", kScopeNone);
	int32 count = groups.size();
	Common::String countKey = scope.getName() + "-count";
	bool groupsResult = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("MeshDiffs::persist(): negative group count %d", count);
		count = 0;
	}

	groups.resize(count);

	bool elementsResult = true;

	for (int32 i = 0; i < count; i++) {
		Common::String key = scope.getName() + Gk3Engine::toString(i);

		if (!Persist::persistHexValue(persist, key.c_str(), &groups[i], &defaultZeroUnsigned))
			elementsResult = false;
	}

	if (!elementsResult)
		groupsResult = false;

	if (!groupsResult)
		result = false;

	persist->endObject();
	return result;
}

} // End of namespace Gk3

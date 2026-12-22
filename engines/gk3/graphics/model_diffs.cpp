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
#include "gk3/graphics/model_diffs.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

bool ModelDiffs::persist(Persist *persist, const char *name) {
	const uint32 defaultZeroUnsigned = 0;

	persist->enterState4(name);

	bool result = Persist::persistHexValue(persist, "mModelDiffs", &flags, &defaultZeroUnsigned);

	PersistScope scope(persist, "mMeshes", kScopeNone);
	int32 count = meshes.size();
	Common::String countKey = scope.getName() + "-count";
	bool meshesResult = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("ModelDiffs::persist(): negative mesh count %d", count);
		count = 0;
	}

	meshes.resize(count);

	bool elementsResult = true;

	for (int32 i = 0; i < count; i++) {
		Common::String key = scope.getName() + Gk3Engine::toString(i);

		if (!meshes[i].persist(persist, key.c_str()))
			elementsResult = false;
	}

	if (!elementsResult)
		meshesResult = false;

	if (!meshesResult)
		result = false;

	persist->leaveState4();
	return result;
}

} // End of namespace Gk3

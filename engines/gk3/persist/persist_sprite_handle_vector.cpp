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
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

bool Persist::persistSpriteHandleVector(const char *name, Common::Array<int> *vector, bool memberScope) {
	PersistScope scope(this, name, memberScope ? kScopeMember : kScopeNone);
	bool result = persistSpriteHandleVectorCount(vector, &scope);

	if (!vector->empty()) {
		int *first = &(*vector)[0];
		if (!persistSpriteHandleVectorElements(first, first + vector->size(), &scope))
			result = false;
	}

	return result;
}

bool Persist::persistSpriteHandleVectorCount(Common::Array<int> *vector, const PersistScope *scope) {
	int32 count = (int32)vector->size();
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistSpriteHandleVectorCount(): negative count %d", count);
		count = 0;
	}

	vector->resize(count, 0);
	return result;
}

} // End of namespace Gk3
